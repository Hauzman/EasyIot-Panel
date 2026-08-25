#include "panel_storage.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "esp_check.h"
#include "nvs.h"
#include "nvs_flash.h"

enum {
    WIFI_SCHEMA_VERSION = 1,
    DEVICE_SCHEMA_VERSION = 2,
    DASHBOARD_SCHEMA_VERSION = 2,
};

static const char *WIFI_NAMESPACE = "panel_wifi";
static const char *DEVICE_NAMESPACE = "panel_devices";
static const char *DASHBOARD_NAMESPACE = "panel_dash";

typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char username[PANEL_DEVICE_USERNAME_MAX + 1];
    char password[PANEL_DEVICE_PASSWORD_MAX + 1];
} legacy_device_credentials_v1_t;
typedef struct {
    size_t count;
    legacy_device_credentials_v1_t devices[PANEL_DEVICE_CREDENTIAL_MAX];
} legacy_device_registry_v1_t;

enum { LEGACY_DASHBOARD_SELECTION_MAX_V1 = 6 };
typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char stable_id[24];
} legacy_dashboard_selection_v1_t;
typedef struct {
    size_t count;
    legacy_dashboard_selection_v1_t
        items[LEGACY_DASHBOARD_SELECTION_MAX_V1];
} legacy_dashboard_registry_v1_t;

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

static bool bounded_string(const char *value, size_t capacity,
                           bool allow_empty)
{
    const size_t length = strnlen(value, capacity);
    return length < capacity && (allow_empty || length > 0);
}

static bool device_credentials_valid(
    const panel_device_credentials_t *credentials)
{
    return credentials &&
           bounded_string(credentials->hardware_id,
                          sizeof(credentials->hardware_id), false) &&
           bounded_string(credentials->display_name,
                          sizeof(credentials->display_name), true) &&
           bounded_string(credentials->host,
                          sizeof(credentials->host), true) &&
           (credentials->host[0] == '\0' || credentials->port != 0) &&
           bounded_string(credentials->username,
                          sizeof(credentials->username), true) &&
           bounded_string(credentials->password,
                          sizeof(credentials->password), true) &&
           (credentials->password[0] == '\0' ||
            credentials->username[0] != '\0');
}

static bool dashboard_registry_valid(const panel_dashboard_registry_t *registry)
{
    if (!registry || registry->count > PANEL_DASHBOARD_SELECTION_MAX)
        return false;
    for (size_t i = 0; i < registry->count; ++i) {
        const panel_dashboard_selection_t *item = &registry->items[i];
        if (!bounded_string(item->hardware_id, sizeof(item->hardware_id), false) ||
            !bounded_string(item->stable_id, sizeof(item->stable_id), false))
            return false;
        for (size_t earlier = 0; earlier < i; ++earlier)
            if (strcmp(item->hardware_id,
                       registry->items[earlier].hardware_id) == 0 &&
                strcmp(item->stable_id,
                       registry->items[earlier].stable_id) == 0)
                return false;
    }
    return true;
}

esp_err_t panel_storage_load_dashboard(panel_dashboard_registry_t *registry)
{
    if (!registry) return ESP_ERR_INVALID_ARG;
    secure_zero(registry, sizeof(*registry));
    nvs_handle_t handle;
    esp_err_t result = nvs_open(DASHBOARD_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    uint8_t schema = 0;
    size_t length = sizeof(*registry);
    result = nvs_get_u8(handle, "schema", &schema);
    if (result == ESP_OK && schema == DASHBOARD_SCHEMA_VERSION) {
        result = nvs_get_blob(handle, "registry", registry, &length);
    } else if (result == ESP_OK && schema == 1) {
        legacy_dashboard_registry_v1_t legacy = {0};
        length = sizeof(legacy);
        result = nvs_get_blob(handle, "registry", &legacy, &length);
        if (result == ESP_OK && length == sizeof(legacy) &&
            legacy.count <= LEGACY_DASHBOARD_SELECTION_MAX_V1) {
            registry->count = legacy.count;
            for (size_t i = 0; i < legacy.count; ++i) {
                strlcpy(registry->items[i].hardware_id,
                        legacy.items[i].hardware_id,
                        sizeof(registry->items[i].hardware_id));
                strlcpy(registry->items[i].stable_id,
                        legacy.items[i].stable_id,
                        sizeof(registry->items[i].stable_id));
            }
            length = sizeof(*registry);
            schema = DASHBOARD_SCHEMA_VERSION;
        }
        secure_zero(&legacy, sizeof(legacy));
    }
    nvs_close(handle);
    if (result == ESP_ERR_NVS_NOT_FOUND || schema != DASHBOARD_SCHEMA_VERSION) {
        secure_zero(registry, sizeof(*registry));
        return ESP_OK;
    }
    if (result != ESP_OK || length != sizeof(*registry) ||
        !dashboard_registry_valid(registry)) {
        secure_zero(registry, sizeof(*registry));
        return result == ESP_OK ? ESP_ERR_INVALID_RESPONSE : result;
    }
    return ESP_OK;
}

esp_err_t panel_storage_save_dashboard(
    const panel_dashboard_registry_t *registry)
{
    if (!dashboard_registry_valid(registry)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open(DASHBOARD_NAMESPACE, NVS_READWRITE, &handle),
                        "panel_storage", "Opening dashboard storage failed");
    esp_err_t result = nvs_set_u8(handle, "schema", DASHBOARD_SCHEMA_VERSION);
    if (result == ESP_OK)
        result = nvs_set_blob(handle, "registry", registry, sizeof(*registry));
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t panel_storage_load_devices(panel_device_registry_t *registry)
{
    if (!registry) return ESP_ERR_INVALID_ARG;
    secure_zero(registry, sizeof(*registry));

    nvs_handle_t handle;
    esp_err_t result = nvs_open(DEVICE_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;

    uint8_t schema = 0;
    size_t length = sizeof(*registry);
    result = nvs_get_u8(handle, "schema", &schema);
    if (result == ESP_OK && schema == DEVICE_SCHEMA_VERSION)
        result = nvs_get_blob(handle, "registry", registry, &length);
    else if (result == ESP_OK && schema == 1) {
        legacy_device_registry_v1_t legacy = {0};
        length = sizeof(legacy);
        result = nvs_get_blob(handle, "registry", &legacy, &length);
        if (result == ESP_OK && length == sizeof(legacy) &&
            legacy.count <= PANEL_DEVICE_CREDENTIAL_MAX) {
            registry->count = legacy.count;
            for (size_t i = 0; i < legacy.count; ++i) {
                strlcpy(registry->devices[i].hardware_id,
                        legacy.devices[i].hardware_id,
                        sizeof(registry->devices[i].hardware_id));
                strlcpy(registry->devices[i].username,
                        legacy.devices[i].username,
                        sizeof(registry->devices[i].username));
                strlcpy(registry->devices[i].password,
                        legacy.devices[i].password,
                        sizeof(registry->devices[i].password));
            }
            length = sizeof(*registry);
            schema = DEVICE_SCHEMA_VERSION;
        }
        secure_zero(&legacy, sizeof(legacy));
    }
    nvs_close(handle);

    if (result == ESP_ERR_NVS_NOT_FOUND || schema != DEVICE_SCHEMA_VERSION) {
        secure_zero(registry, sizeof(*registry));
        return ESP_OK;
    }
    if (result != ESP_OK) {
        secure_zero(registry, sizeof(*registry));
        return result;
    }
    if (length != sizeof(*registry) ||
        registry->count > PANEL_DEVICE_CREDENTIAL_MAX) {
        secure_zero(registry, sizeof(*registry));
        return ESP_ERR_INVALID_SIZE;
    }
    for (size_t index = 0; index < registry->count; ++index) {
        if (!device_credentials_valid(&registry->devices[index])) {
            secure_zero(registry, sizeof(*registry));
            return ESP_ERR_INVALID_RESPONSE;
        }
        for (size_t earlier = 0; earlier < index; ++earlier) {
            if (strcmp(registry->devices[index].hardware_id,
                       registry->devices[earlier].hardware_id) == 0) {
                secure_zero(registry, sizeof(*registry));
                return ESP_ERR_INVALID_RESPONSE;
            }
        }
    }
    return ESP_OK;
}

esp_err_t panel_storage_save_device(
    const panel_device_credentials_t *credentials)
{
    if (!device_credentials_valid(credentials)) return ESP_ERR_INVALID_ARG;

    // Keep the bounded registry off caller task stacks. This function runs
    // after HTTP authentication on a modest FreeRTOS worker stack.
    panel_device_registry_t *registry = calloc(1, sizeof(*registry));
    if (!registry) return ESP_ERR_NO_MEM;
    esp_err_t result = panel_storage_load_devices(registry);
    if (result != ESP_OK) {
        secure_zero(registry, sizeof(*registry));
        free(registry);
        return result;
    }

    size_t target = registry->count;
    for (size_t index = 0; index < registry->count; ++index) {
        if (strcmp(registry->devices[index].hardware_id,
                   credentials->hardware_id) == 0) {
            target = index;
            break;
        }
    }
    if (target == registry->count) {
        if (registry->count >= PANEL_DEVICE_CREDENTIAL_MAX) {
            secure_zero(registry, sizeof(*registry));
            free(registry);
            return ESP_ERR_NO_MEM;
        }
        ++registry->count;
    }
    const bool dashboard_configured =
        target < registry->count &&
        registry->devices[target].dashboard_configured;
    registry->devices[target] = *credentials;
    if (dashboard_configured)
        registry->devices[target].dashboard_configured = true;

    nvs_handle_t handle;
    result = nvs_open(DEVICE_NAMESPACE, NVS_READWRITE, &handle);
    if (result != ESP_OK) {
        secure_zero(registry, sizeof(*registry));
        free(registry);
        return result;
    }
    result = nvs_set_u8(handle, "schema", DEVICE_SCHEMA_VERSION);
    if (result == ESP_OK)
        result = nvs_set_blob(handle, "registry", registry,
                              sizeof(*registry));
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    secure_zero(registry, sizeof(*registry));
    free(registry);
    return result;
}
