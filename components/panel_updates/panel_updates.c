#include "panel_updates.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"

static panel_update_result_t read_release(esp_http_client_handle_t client,
                                         const char *installed,
                                         char *buffer, int64_t deadline)
{
    const panel_update_result_t unavailable = { .state = PANEL_UPDATE_UNAVAILABLE };
    const panel_update_result_t invalid = { .state = PANEL_UPDATE_INVALID_RELEASE };
    const int64_t declared_length = esp_http_client_fetch_headers(client);
    if (declared_length < 0 || esp_http_client_get_status_code(client) != 200)
        return unavailable;
    if (declared_length > PANEL_UPDATE_MAX_RESPONSE) return invalid;

    size_t length = 0;
    while (esp_timer_get_time() < deadline) {
        size_t remaining = PANEL_UPDATE_MAX_RESPONSE + 1 - length;
        const int received = esp_http_client_read(
            client, buffer + length, remaining > 1024 ? 1024 : (int)remaining);
        if (received < 0) break;
        length += (size_t)received;
        if (length > PANEL_UPDATE_MAX_RESPONSE) return invalid;
        // Check after draining buffered bytes, including bytes read with headers.
        if (received == 0 && esp_http_client_is_complete_data_received(client))
            return panel_update_parse_release(buffer, length, installed);
        if (received == 0) break;
    }
    return unavailable;
}

panel_update_result_t panel_update_check(const char *installed)
{
    static const char url[] = CONFIG_EASYIOT_PANEL_RELEASE_FEED;
    panel_update_result_t result = { .state = PANEL_UPDATE_UNAVAILABLE };
    if (strncmp(url, "https://", 8)) return result;
    char *buffer = heap_caps_malloc(PANEL_UPDATE_MAX_RESPONSE + 1,
                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buffer) return result;

    esp_http_client_config_t config = {
        .url = url,
        .user_agent = "EasyIot-Panel",
        .timeout_ms = 5000,
        .disable_auto_redirect = true,
    };
    config.crt_bundle_attach = esp_crt_bundle_attach;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client) {
        const int64_t deadline = esp_timer_get_time() + 12000000;
        if (esp_http_client_set_header(client, "Accept",
                                      "application/vnd.github+json") == ESP_OK &&
            esp_http_client_open(client, 0) == ESP_OK)
            result = read_release(client, installed, buffer, deadline);
        esp_http_client_cleanup(client);
    }
    free(buffer);
    return result;
}

bool panel_board_release_check(const char *variant, char latest[PANEL_UPDATE_VERSION_SIZE])
{
    static const char base[] = CONFIG_EASYIOT_BOARD_RELEASE_BASE;
    latest[0] = 0;
    if (strncmp(base, "https://", 8) || !variant || !variant[0] ||
        strlen(variant) >= 24 || strspn(variant, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") != strlen(variant))
        return false;
    char url[sizeof(base) + 24];
    snprintf(url, sizeof(url), "%s/%s", base, variant);
    esp_http_client_config_t config = {
        .url = url, .timeout_ms = 4000, .disable_auto_redirect = true,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    bool ok = false;
    const int64_t deadline = esp_timer_get_time() + 12000000;
    if (esp_http_client_open(client, 0) == ESP_OK) {
        char body[97];
        const int64_t size = esp_http_client_fetch_headers(client);
        if (size >= 0 && size < (int64_t)sizeof(body) && esp_http_client_get_status_code(client) == 200) {
            size_t length = 0;
            while (length < sizeof(body) && esp_timer_get_time() < deadline) {
                const int got = esp_http_client_read(client, body + length, sizeof(body) - length);
                if (got < 0) break;
                length += got;
                if (got == 0 && esp_http_client_is_complete_data_received(client)) {
                    ok = panel_board_release_parse(body, length, latest);
                    break;
                }
                if (!got) break;
            }
        }
    }
    esp_http_client_cleanup(client);
    return ok;
}
