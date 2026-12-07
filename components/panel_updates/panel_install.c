#include "panel_updates.h"

#include <stdlib.h>
#include <string.h>
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_timer.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"

enum { HEADER_SIZE = 84, BLOCK_SIZE = 2048 };
extern const unsigned char public_key[] asm("_binary_ota_public_pem_start");
extern const unsigned char public_key_end[] asm("_binary_ota_public_pem_end");

bool panel_update_can_install(void)
{
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_partition_t *target = esp_ota_get_next_update_partition(NULL);
    const esp_partition_t *data = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, NULL);
    return running && target && data && running->address != target->address &&
           ((running->address == 0x10000 && target->address == 0x420000) ||
            (running->address == 0x420000 && target->address == 0x10000)) &&
           running->size == 0x3d0000 && target->size == running->size &&
           data->address == 0x7f0000 && data->size == 0x2000;
#else
    return false;
#endif
}

static bool open_asset(esp_http_client_handle_t client)
{
    for (unsigned hop = 0; hop <= 3; ++hop) {
        if (esp_http_client_get_transport_type(client) != HTTP_TRANSPORT_OVER_SSL ||
            esp_http_client_open(client, 0) != ESP_OK ||
            esp_http_client_fetch_headers(client) < 0) return false;
        int code = esp_http_client_get_status_code(client);
        if (code == 200) return true;
        if (code != 301 && code != 302 && code != 303 && code != 307 && code != 308)
            return false;
        if (esp_http_client_set_redirection(client) != ESP_OK) return false;
        esp_http_client_close(client);
    }
    return false;
}

static bool read_bytes(esp_http_client_handle_t client, void *dest, size_t count,
                       int64_t deadline)
{
    char *bytes = dest;
    while (count && esp_timer_get_time() < deadline) {
        int n = esp_http_client_read(client, bytes, count);
        if (n <= 0) return false;
        bytes += n;
        count -= (size_t)n;
    }
    return count == 0;
}

static bool verified_header(const uint8_t header[HEADER_SIZE], const uint8_t *sig,
                            size_t sig_size, const char *version)
{
    if (memcmp(header, "EasyIot-S3-OTA1\0", 16) ||
        strncmp((const char *)header + 16, version, PANEL_UPDATE_VERSION_SIZE))
        return false;
    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    uint8_t hash[32];
    bool ok = mbedtls_sha256(header, HEADER_SIZE, hash, 0) == 0 &&
              mbedtls_pk_parse_public_key(&pk, public_key, public_key_end - public_key) == 0 &&
              mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, sizeof(hash), sig, sig_size) == 0;
    mbedtls_pk_free(&pk);
    return ok;
}

static bool install_stream(esp_http_client_handle_t client, panel_update_result_t *release,
                           panel_update_report_t report, uint8_t *block)
{
    int64_t deadline = esp_timer_get_time() + 300000000LL;
    uint8_t header[HEADER_SIZE], sig[72], sig_len;
    if (!read_bytes(client, header, sizeof(header), deadline) ||
        !read_bytes(client, &sig_len, 1, deadline) || !sig_len || sig_len > sizeof(sig) ||
        !read_bytes(client, sig, sig_len, deadline) ||
        !verified_header(header, sig, sig_len, release->version)) return false;

    const esp_partition_t *target = esp_ota_get_next_update_partition(NULL);
    uint32_t size;
    memcpy(&size, header + 48, sizeof(size)); // Little endian on ESP32-S3.
    int64_t content_length = esp_http_client_get_content_length(client);
    if (!target || size < 256 || size > target->size ||
        (content_length > 0 && content_length != HEADER_SIZE + 1U + sig_len + size))
        return false;

    esp_ota_handle_t ota;
    if (esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) return false;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool ok = mbedtls_sha256_starts(&sha, 0) == 0;
    int64_t next_progress_us = 0;
    for (uint32_t written = 0; ok && written < size;) {
        size_t n = size - written < BLOCK_SIZE ? size - written : BLOCK_SIZE;
        ok = read_bytes(client, block, n, deadline) &&
             mbedtls_sha256_update(&sha, block, n) == 0 &&
             esp_ota_write(ota, block, n) == ESP_OK;
        if (!ok) break;
        written += n;
        unsigned percent = written * 100U / size;
        // LVGL redraws an entire frame on this panel. Coalesce intermediate
        // percentages while always delivering the final byte count.
        const int64_t now = esp_timer_get_time();
        if (percent != release->percent && (now >= next_progress_us || written == size)) {
            release->percent = percent;
            next_progress_us = now + 250000;
            report(release);
        }
    }
    uint8_t digest[32];
    ok = ok && esp_http_client_read(client, (char *)block, 1) == 0 &&
         esp_http_client_is_complete_data_received(client) &&
         mbedtls_sha256_finish(&sha, digest) == 0 && !memcmp(digest, header + 52, sizeof(digest));
    mbedtls_sha256_free(&sha);
    if (!ok) {
        esp_ota_abort(ota);
        return false;
    }
    release->state = PANEL_UPDATE_VERIFYING;
    report(release);
    esp_app_desc_t desc;
    return esp_ota_end(ota) == ESP_OK &&
           esp_ota_get_partition_description(target, &desc) == ESP_OK &&
           !strncmp(desc.project_name, "easyiot_panel", sizeof(desc.project_name)) &&
           !strncmp(desc.version, release->version, sizeof(desc.version)) &&
           esp_ota_set_boot_partition(target) == ESP_OK;
}

bool panel_update_install(panel_update_result_t *release, panel_update_report_t report)
{
    if (!release || !report || !panel_update_can_install() ||
        !panel_update_is_newer(release->version, esp_app_get_description()->version) ||
        strncmp(release->asset_url, "https://", 8))
        return false;
    esp_http_client_config_t config = {
        .url = release->asset_url, .timeout_ms = 10000,
        .user_agent = "EasyIot-Panel", .disable_auto_redirect = true,
        .buffer_size_tx = 3072,
    };
    config.crt_bundle_attach = esp_crt_bundle_attach;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    uint8_t *block = malloc(BLOCK_SIZE);
    bool ok = block && client && open_asset(client) && install_stream(client, release, report, block);
    if (client) esp_http_client_cleanup(client);
    free(block);
    return ok;
}
