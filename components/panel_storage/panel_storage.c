#include "panel_storage.h"

#include <stdint.h>
#include <string.h>

#include "esp_check.h"
#include "nvs.h"
#include "nvs_flash.h"

enum {
    WIFI_SCHEMA_VERSION = 1,
};

static const char *WIFI_NAMESPACE = "panel_wifi";

static void secure_zero(void *memory, size_t length)
{
    volatile unsigned char *bytes = memory;
    while (length-- > 0) {
        *bytes++ = 0;
    }
}

esp_err_t panel_storage_init(void)
{
    esp_err_t result = nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES ||
        result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), "panel_storage",
                            "NVS recovery erase failed");
        result = nvs_flash_init();
    }
    return result;
}

esp_err_t panel_storage_load_wifi(panel_wifi_credentials_t *credentials,
                                  bool *found)
{
    if (credentials == NULL || found == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *found = false;
    secure_zero(credentials, sizeof(*credentials));

    nvs_handle_t handle;
    esp_err_t result = nvs_open(WIFI_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK;
    }
    if (result != ESP_OK) {
        return result;
    }

    uint8_t schema = 0;
    size_t ssid_length = sizeof(credentials->ssid);
    size_t password_length = sizeof(credentials->password);
    result = nvs_get_u8(handle, "schema", &schema);
    if (result == ESP_OK && schema == WIFI_SCHEMA_VERSION) {
        result = nvs_get_str(handle, "ssid", credentials->ssid, &ssid_length);
    }
    if (result == ESP_OK) {
        result = nvs_get_str(handle, "password", credentials->password,
                             &password_length);
    }
    nvs_close(handle);

    if (result == ESP_ERR_NVS_NOT_FOUND || schema != WIFI_SCHEMA_VERSION) {
        secure_zero(credentials, sizeof(*credentials));
        return ESP_OK;
    }
    if (result != ESP_OK || ssid_length <= 1 ||
        ssid_length > sizeof(credentials->ssid) ||
        password_length > sizeof(credentials->password)) {
        secure_zero(credentials, sizeof(*credentials));
        return result == ESP_OK ? ESP_ERR_INVALID_SIZE : result;
    }

    *found = true;
    return ESP_OK;
}

esp_err_t panel_storage_save_wifi(const panel_wifi_credentials_t *credentials)
{
    if (credentials == NULL || credentials->ssid[0] == '\0') {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open(WIFI_NAMESPACE, NVS_READWRITE, &handle),
                        "panel_storage", "Opening Wi-Fi storage failed");

    esp_err_t result = nvs_set_u8(handle, "schema", WIFI_SCHEMA_VERSION);
    if (result == ESP_OK) {
        result = nvs_set_str(handle, "ssid", credentials->ssid);
    }
    if (result == ESP_OK) {
        result = nvs_set_str(handle, "password", credentials->password);
    }
    if (result == ESP_OK) {
        result = nvs_commit(handle);
    }
    nvs_close(handle);
    return result;
}

esp_err_t panel_storage_clear_wifi(void)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(WIFI_NAMESPACE, NVS_READWRITE, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK;
    }
    if (result != ESP_OK) {
        return result;
    }

    result = nvs_erase_all(handle);
    if (result == ESP_OK) {
        result = nvs_commit(handle);
    }
    nvs_close(handle);
    return result;
}
