#include "panel_storage.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "device_registry_migration.h"
#include "nvs.h"
#include "nvs_flash.h"

enum {
    WIFI_SCHEMA_VERSION = 2,
    APPEARANCE_SCHEMA_VERSION = 1,
    DISPLAY_SCHEMA_VERSION = 1,
    TIME_SCHEMA_VERSION = 1,
    DEVICE_SCHEMA_VERSION = 3,
    DASHBOARD_SCHEMA_VERSION = 6,
};

static const char *WIFI_NAMESPACE = "panel_wifi";
static const char *APPEARANCE_NAMESPACE = "panel_ui";
static const char *DISPLAY_NAMESPACE = "panel_display";
static const char *TIME_NAMESPACE = "panel_time";
static const char *DEVICE_NAMESPACE = "panel_devices";
static const char *DEVICE_REMOVE_PENDING_KEY = "remove_id";
static const char *DASHBOARD_NAMESPACE = "panel_dash";
static const char *DASHBOARD_PARTITION = "paneldash";

_Static_assert(sizeof(panel_dashboard_registry_t) <= 2048,
               "one dashboard profile must fit comfortably in one NVS update");

typedef struct {
    uint8_t count;
    uint8_t reserved[7];
    uint64_t network_ids[PANEL_DASHBOARD_PROFILE_MAX];
} dashboard_profile_metadata_v5_t;

// Schema 5 used the same compiler layout but left the final byte inside the
// selection's alignment padding. The assertion makes the one-time reader fail
// at build time if a toolchain change would make direct blob conversion unsafe.
typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char stable_id[24];
    char display_name[24];
    char family[32];
    char driver[32];
    easyiot_feature_kind_t kind;
    bool milestone_binary_control;
    bool presentation_verified;
} dashboard_selection_v5_t;
_Static_assert(sizeof(dashboard_selection_v5_t) ==
                   sizeof(panel_dashboard_selection_t),
               "schema-5 dashboard selection layout changed");

static const char *DASHBOARD_PROFILE_KEYS[PANEL_DASHBOARD_PROFILE_MAX] = {
    "profile0", "profile1", "profile2", "profile3",
};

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

typedef struct {
    size_t count;
    legacy_dashboard_selection_v1_t
        items[PANEL_DASHBOARD_SELECTION_MAX];
} legacy_dashboard_registry_v2_t;

static void secure_zero(void *memory, size_t length)
{
    volatile unsigned char *bytes = memory;
    while (length-- > 0) {
        *bytes++ = 0;
    }
}

esp_err_t panel_storage_init(bool allow_dashboard_recovery)
{
    esp_err_t result = nvs_flash_init();
    // Wi-Fi and board credentials must never be silently erased as a storage
    // recovery side effect. Surface default-NVS damage to the caller instead.
    ESP_RETURN_ON_ERROR(result, "panel_storage",
                        "Credential storage init failed");
    result = nvs_flash_init_partition(DASHBOARD_PARTITION);
    if (allow_dashboard_recovery &&
        (result == ESP_ERR_NVS_NO_FREE_PAGES ||
         result == ESP_ERR_NVS_NEW_VERSION_FOUND)) {
        ESP_RETURN_ON_ERROR(nvs_flash_erase_partition(DASHBOARD_PARTITION),
                            "panel_storage",
                            "Dashboard NVS recovery erase failed");
        result = nvs_flash_init_partition(DASHBOARD_PARTITION);
    }
    return result;
}

esp_err_t panel_storage_load_wifi_networks(panel_wifi_registry_t *registry)
{
    if (!registry) return ESP_ERR_INVALID_ARG;
    secure_zero(registry, sizeof(*registry));

    nvs_handle_t handle;
    esp_err_t result = nvs_open(WIFI_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK;
    }
    if (result != ESP_OK) {
        return result;
    }

    uint8_t schema = 0;
    result = nvs_get_u8(handle, "schema", &schema);
    if (result == ESP_OK && schema == WIFI_SCHEMA_VERSION) {
        size_t length = 0;
        result = nvs_get_blob(handle, "networks", NULL, &length);
        if (result == ESP_OK && length == sizeof(*registry))
            result = nvs_get_blob(handle, "networks", registry, &length);
        else if (result == ESP_OK)
            result = ESP_ERR_INVALID_SIZE;
    } else if (result == ESP_OK && schema == 1) {
        // Schema 1 stored one SSID/password pair. Keep it in memory and write
        // schema 2 only after a later successful connection; failed boots must
        // never destroy the only credential copy.
        size_t ssid_length = sizeof(registry->networks[0].ssid);
        size_t password_length = sizeof(registry->networks[0].password);
        result = nvs_get_str(handle, "ssid", registry->networks[0].ssid,
                             &ssid_length);
        if (result == ESP_OK)
            result = nvs_get_str(handle, "password",
                                 registry->networks[0].password,
                                 &password_length);
        if (result == ESP_OK) registry->count = 1;
    }
    nvs_close(handle);

    if (result == ESP_ERR_NVS_NOT_FOUND) {
        secure_zero(registry, sizeof(*registry));
        return ESP_OK;
    }
    if (result != ESP_OK ||
        (schema != WIFI_SCHEMA_VERSION && schema != 1) ||
        !panel_wifi_registry_valid(registry)) {
        secure_zero(registry, sizeof(*registry));
        return result == ESP_OK ? ESP_ERR_INVALID_STATE : result;
    }
    return ESP_OK;
}

esp_err_t panel_storage_save_wifi_networks(
    const panel_wifi_registry_t *registry)
{
    if (!panel_wifi_registry_valid(registry)) return ESP_ERR_INVALID_ARG;
    if (registry->count == 0) return panel_storage_clear_wifi();

    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open(WIFI_NAMESPACE, NVS_READWRITE, &handle),
                        "panel_storage", "Opening Wi-Fi storage failed");

    esp_err_t result = nvs_set_blob(handle, "networks", registry,
                                    sizeof(*registry));
    if (result == ESP_OK)
        result = nvs_set_u8(handle, "schema", WIFI_SCHEMA_VERSION);
    if (result == ESP_OK) result = nvs_erase_key(handle, "ssid");
    if (result == ESP_ERR_NVS_NOT_FOUND) result = ESP_OK;
    if (result == ESP_OK) result = nvs_erase_key(handle, "password");
    if (result == ESP_ERR_NVS_NOT_FOUND) result = ESP_OK;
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

esp_err_t panel_storage_load_color_scheme(panel_color_scheme_t *scheme,
                                          bool *found)
{
    if (!scheme || !found) return ESP_ERR_INVALID_ARG;
    *scheme = PANEL_COLOR_SCHEME_DARK;
    *found = false;

    nvs_handle_t handle;
    esp_err_t result = nvs_open(APPEARANCE_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;

    uint8_t schema = 0;
    uint8_t stored = 0;
    result = nvs_get_u8(handle, "schema", &schema);
    if (result == ESP_OK && schema == APPEARANCE_SCHEMA_VERSION)
        result = nvs_get_u8(handle, "scheme", &stored);
    nvs_close(handle);

    if (result == ESP_ERR_NVS_NOT_FOUND || schema != APPEARANCE_SCHEMA_VERSION)
        return ESP_OK;
    if (result != ESP_OK) return result;
    const panel_color_scheme_t candidate = (panel_color_scheme_t)stored;
    if (!panel_color_scheme_valid(candidate)) return ESP_ERR_INVALID_STATE;
    *scheme = candidate;
    *found = true;
    return ESP_OK;
}

esp_err_t panel_storage_save_color_scheme(panel_color_scheme_t scheme)
{
    if (!panel_color_scheme_valid(scheme)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open(APPEARANCE_NAMESPACE, NVS_READWRITE, &handle),
                        "panel_storage", "Opening appearance storage failed");
    esp_err_t result =
        nvs_set_u8(handle, "schema", APPEARANCE_SCHEMA_VERSION);
    if (result == ESP_OK)
        result = nvs_set_u8(handle, "scheme", (uint8_t)scheme);
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t panel_storage_load_display_settings(panel_display_settings_t *settings,
                                             bool *found)
{
    if (!settings || !found) return ESP_ERR_INVALID_ARG;
    *settings = (panel_display_settings_t){0};
    *found = false;

    nvs_handle_t handle;
    esp_err_t result = nvs_open(DISPLAY_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;

    uint8_t schema = 0;
    result = nvs_get_u8(handle, "schema", &schema);
    if (result != ESP_OK || schema != DISPLAY_SCHEMA_VERSION) {
        nvs_close(handle);
        return result == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : result;
    }

    // One NVS value commits both dropdowns together, including after a power cut.
    uint16_t timers = 0;
    result = nvs_get_u16(handle, "timers", &timers);
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        uint8_t old_timeout = 0;
        result = nvs_get_u8(handle, "timeout", &old_timeout);
        timers = old_timeout; // Old settings default the menu timer to Off.
    }
    nvs_close(handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    panel_display_settings_t candidate = {
        .screen = (panel_display_timeout_t)(timers & 0xff),
        .menu = (panel_menu_timeout_t)(timers >> 8),
    };
    if (!panel_display_settings_valid(candidate)) return ESP_ERR_INVALID_STATE;
    *settings = candidate;
    *found = true;
    return ESP_OK;
}

esp_err_t panel_storage_save_display_settings(panel_display_settings_t settings)
{
    if (!panel_display_settings_valid(settings)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open(DISPLAY_NAMESPACE, NVS_READWRITE, &handle),
                        "panel_storage", "Opening display storage failed");
    esp_err_t result = nvs_set_u8(handle, "schema", DISPLAY_SCHEMA_VERSION);
    const uint16_t timers = (uint16_t)settings.screen | ((uint16_t)settings.menu << 8);
    if (result == ESP_OK) result = nvs_set_u16(handle, "timers", timers);
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t panel_storage_load_timezone(panel_timezone_t *timezone, bool *found)
{
    if (!timezone || !found) return ESP_ERR_INVALID_ARG;
    *timezone = PANEL_TIMEZONE_UTC;
    *found = false;

    nvs_handle_t handle;
    esp_err_t result = nvs_open(TIME_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;

    uint8_t schema = 0;
    uint8_t stored = 0;
    result = nvs_get_u8(handle, "schema", &schema);
    if (result == ESP_OK && schema == TIME_SCHEMA_VERSION)
        result = nvs_get_u8(handle, "timezone", &stored);
    nvs_close(handle);

    if (result == ESP_ERR_NVS_NOT_FOUND || schema != TIME_SCHEMA_VERSION)
        return ESP_OK;
    if (result != ESP_OK) return result;
    const panel_timezone_t candidate = (panel_timezone_t)stored;
    if (!panel_timezone_valid(candidate)) return ESP_ERR_INVALID_STATE;
    *timezone = candidate;
    *found = true;
    return ESP_OK;
}

esp_err_t panel_storage_save_timezone(panel_timezone_t timezone)
{
    if (!panel_timezone_valid(timezone)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open(TIME_NAMESPACE, NVS_READWRITE, &handle),
                        "panel_storage", "Opening time storage failed");
    esp_err_t result = nvs_set_u8(handle, "schema", TIME_SCHEMA_VERSION);
    if (result == ESP_OK)
        result = nvs_set_u8(handle, "timezone", (uint8_t)timezone);
    if (result == ESP_OK) result = nvs_commit(handle);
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
           bounded_string(credentials->firmware,
                          sizeof(credentials->firmware), true) &&
           (credentials->host[0] == '\0' || credentials->port != 0) &&
           bounded_string(credentials->username,
                          sizeof(credentials->username), true) &&
           bounded_string(credentials->password,
                          sizeof(credentials->password), true) &&
           (credentials->password[0] == '\0' ||
            credentials->username[0] != '\0');
}

static bool device_registry_valid(const panel_device_registry_t *registry)
{
    if (!registry || registry->count > PANEL_DEVICE_CREDENTIAL_MAX)
        return false;
    for (size_t index = 0; index < registry->count; ++index) {
        if (!device_credentials_valid(&registry->devices[index])) return false;
        for (size_t earlier = 0; earlier < index; ++earlier)
            if (strcmp(registry->devices[index].hardware_id,
                       registry->devices[earlier].hardware_id) == 0)
                return false;
    }
    return true;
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
        if (item->presentation_verified) {
            easyiot_feature_t feature = {0};
            if (!panel_dashboard_selection_feature(item, &feature))
                return false;
        } else if (item->display_name[0] || item->family[0] ||
                   item->driver[0] || item->kind != EASYIOT_FEATURE_UNKNOWN ||
                   item->milestone_binary_control) {
            return false;
        }
        for (size_t earlier = 0; earlier < i; ++earlier)
            if (strcmp(item->hardware_id,
                       registry->items[earlier].hardware_id) == 0 &&
                strcmp(item->stable_id,
                       registry->items[earlier].stable_id) == 0)
                return false;
    }
    return true;
}

static bool dashboard_profiles_normalize_slots(
    panel_dashboard_profile_store_t *profiles)
{
    if (!profiles || profiles->count > PANEL_DASHBOARD_PROFILE_MAX ||
        !panel_dashboard_normalize_slots(&profiles->unassigned))
        return false;
    for (size_t index = 0; index < profiles->count; ++index)
        if (!panel_dashboard_normalize_slots(
                &profiles->profiles[index].dashboard))
            return false;
    return true;
}

static bool dashboard_profiles_clear_legacy_slots(
    panel_dashboard_profile_store_t *profiles)
{
    if (!profiles || profiles->count > PANEL_DASHBOARD_PROFILE_MAX ||
        profiles->unassigned.count > PANEL_DASHBOARD_SELECTION_MAX)
        return false;
    for (size_t index = 0; index < profiles->unassigned.count; ++index)
        profiles->unassigned.items[index].slot = 0;
    for (size_t profile = 0; profile < profiles->count; ++profile) {
        if (profiles->profiles[profile].dashboard.count >
            PANEL_DASHBOARD_SELECTION_MAX)
            return false;
        for (size_t index = 0;
             index < profiles->profiles[profile].dashboard.count; ++index)
            profiles->profiles[profile].dashboard.items[index].slot = 0;
    }
    return true;
}

esp_err_t panel_storage_load_dashboard_profiles(
    panel_dashboard_profile_store_t *profiles)
{
    if (!profiles) return ESP_ERR_INVALID_ARG;
    secure_zero(profiles, sizeof(*profiles));
    nvs_handle_t handle;
    esp_err_t result = nvs_open_from_partition(
        DASHBOARD_PARTITION, DASHBOARD_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND)
        // One-time compatibility path for schema 1-4 stored in default NVS.
        result = nvs_open(DASHBOARD_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    uint8_t schema = 0;
    size_t length = sizeof(*profiles);
    result = nvs_get_u8(handle, "schema", &schema);
    if (result == ESP_OK &&
        (schema == DASHBOARD_SCHEMA_VERSION || schema == 5)) {
        const bool legacy_compact_order = schema == 5;
        dashboard_profile_metadata_v5_t metadata = {0};
        length = sizeof(metadata);
        result = nvs_get_blob(handle, "meta", &metadata, &length);
        if (result == ESP_OK &&
            (length != sizeof(metadata) ||
             metadata.count > PANEL_DASHBOARD_PROFILE_MAX))
            result = ESP_ERR_INVALID_RESPONSE;
        if (result == ESP_OK) {
            length = sizeof(profiles->unassigned);
            result = nvs_get_blob(handle, "unassigned",
                                  &profiles->unassigned, &length);
            if (result == ESP_OK && length != sizeof(profiles->unassigned))
                result = ESP_ERR_INVALID_RESPONSE;
        }
        for (size_t i = 0; result == ESP_OK && i < metadata.count; ++i) {
            if (!metadata.network_ids[i]) {
                result = ESP_ERR_INVALID_RESPONSE;
                break;
            }
            profiles->profiles[i].network_id = metadata.network_ids[i];
            length = sizeof(profiles->profiles[i].dashboard);
            result = nvs_get_blob(handle, DASHBOARD_PROFILE_KEYS[i],
                                  &profiles->profiles[i].dashboard, &length);
            if (result == ESP_OK &&
                length != sizeof(profiles->profiles[i].dashboard))
                result = ESP_ERR_INVALID_RESPONSE;
        }
        profiles->count = result == ESP_OK ? metadata.count : 0;
        if (result == ESP_OK && legacy_compact_order) {
            if (dashboard_profiles_clear_legacy_slots(profiles))
                schema = DASHBOARD_SCHEMA_VERSION;
            else
                result = ESP_ERR_INVALID_RESPONSE;
        }
        secure_zero(&metadata, sizeof(metadata));
        length = sizeof(*profiles);
    } else if (result == ESP_OK && schema == 4) {
        // Schema 4 used one monolithic blob. Load it once so the next save can
        // migrate to independently replaceable records without losing choices.
        result = nvs_get_blob(handle, "profiles", profiles, &length);
        if (result == ESP_OK && length == sizeof(*profiles)) {
            if (dashboard_profiles_clear_legacy_slots(profiles))
                schema = DASHBOARD_SCHEMA_VERSION;
            else
                result = ESP_ERR_INVALID_RESPONSE;
        }
    } else if (result == ESP_OK && schema == 3) {
        panel_dashboard_registry_t legacy = {0};
        length = sizeof(legacy);
        result = nvs_get_blob(handle, "registry", &legacy, &length);
        if (result == ESP_OK && length == sizeof(legacy) &&
            dashboard_registry_valid(&legacy)) {
            profiles->unassigned = legacy;
            if (dashboard_profiles_clear_legacy_slots(profiles)) {
                length = sizeof(*profiles);
                schema = DASHBOARD_SCHEMA_VERSION;
            } else {
                result = ESP_ERR_INVALID_RESPONSE;
            }
        } else if (result == ESP_OK) {
            result = ESP_ERR_INVALID_RESPONSE;
        }
        secure_zero(&legacy, sizeof(legacy));
    } else if (result == ESP_OK && schema == 2) {
        legacy_dashboard_registry_v2_t legacy = {0};
        length = sizeof(legacy);
        result = nvs_get_blob(handle, "registry", &legacy, &length);
        if (result == ESP_OK && length == sizeof(legacy) &&
            legacy.count <= PANEL_DASHBOARD_SELECTION_MAX) {
            profiles->unassigned.count = legacy.count;
            for (size_t i = 0; i < legacy.count; ++i) {
                strlcpy(profiles->unassigned.items[i].hardware_id,
                        legacy.items[i].hardware_id,
                        sizeof(profiles->unassigned.items[i].hardware_id));
                strlcpy(profiles->unassigned.items[i].stable_id,
                        legacy.items[i].stable_id,
                        sizeof(profiles->unassigned.items[i].stable_id));
            }
            length = sizeof(*profiles);
            schema = DASHBOARD_SCHEMA_VERSION;
        }
        secure_zero(&legacy, sizeof(legacy));
    } else if (result == ESP_OK && schema == 1) {
        legacy_dashboard_registry_v1_t legacy = {0};
        length = sizeof(legacy);
        result = nvs_get_blob(handle, "registry", &legacy, &length);
        if (result == ESP_OK && length == sizeof(legacy) &&
            legacy.count <= LEGACY_DASHBOARD_SELECTION_MAX_V1) {
            profiles->unassigned.count = legacy.count;
            for (size_t i = 0; i < legacy.count; ++i) {
                strlcpy(profiles->unassigned.items[i].hardware_id,
                        legacy.items[i].hardware_id,
                        sizeof(profiles->unassigned.items[i].hardware_id));
                strlcpy(profiles->unassigned.items[i].stable_id,
                        legacy.items[i].stable_id,
                        sizeof(profiles->unassigned.items[i].stable_id));
            }
            length = sizeof(*profiles);
            schema = DASHBOARD_SCHEMA_VERSION;
        }
        secure_zero(&legacy, sizeof(legacy));
    }
    nvs_close(handle);
    if (result == ESP_ERR_NVS_NOT_FOUND || schema != DASHBOARD_SCHEMA_VERSION) {
        secure_zero(profiles, sizeof(*profiles));
        return ESP_OK;
    }
    if (result == ESP_OK && length == sizeof(*profiles) &&
        !dashboard_profiles_normalize_slots(profiles))
        result = ESP_ERR_INVALID_RESPONSE;
    if (result != ESP_OK || length != sizeof(*profiles) ||
        !panel_dashboard_profile_store_valid(profiles)) {
        secure_zero(profiles, sizeof(*profiles));
        return result == ESP_OK ? ESP_ERR_INVALID_RESPONSE : result;
    }
    return ESP_OK;
}

esp_err_t panel_storage_save_dashboard_profiles(
    const panel_dashboard_profile_store_t *profiles)
{
    if (!panel_dashboard_profile_store_valid(profiles))
        return ESP_ERR_INVALID_ARG;
    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open_from_partition(
                            DASHBOARD_PARTITION, DASHBOARD_NAMESPACE,
                            NVS_READWRITE, &handle),
                        "panel_storage", "Opening dashboard storage failed");
    uint8_t stored_schema = 0;
    esp_err_t result = nvs_get_u8(handle, "schema", &stored_schema);
    if (result == ESP_ERR_NVS_NOT_FOUND) result = ESP_OK;

    // The schema-4 all-in-one blob can consume enough pages that NVS cannot
    // atomically replace it. Clear only this namespace before the one-time
    // migration; Wi-Fi and device credentials live in separate namespaces.
    if (result == ESP_OK && stored_schema != DASHBOARD_SCHEMA_VERSION) {
        result = nvs_erase_all(handle);
        if (result == ESP_OK) result = nvs_commit(handle);
    }

    panel_dashboard_registry_t *existing = NULL;
    if (result == ESP_OK) {
        existing = heap_caps_malloc(sizeof(*existing),
                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!existing) result = ESP_ERR_NO_MEM;
    }

    if (result == ESP_OK) {
        size_t length = sizeof(*existing);
        esp_err_t found = nvs_get_blob(handle, "unassigned", existing,
                                       &length);
        if (found != ESP_OK || length != sizeof(*existing) ||
            memcmp(existing, &profiles->unassigned, sizeof(*existing)) != 0)
            result = nvs_set_blob(handle, "unassigned",
                                  &profiles->unassigned,
                                  sizeof(profiles->unassigned));
    }

    for (size_t i = 0; result == ESP_OK &&
                       i < PANEL_DASHBOARD_PROFILE_MAX; ++i) {
        if (i < profiles->count) {
            size_t length = sizeof(*existing);
            esp_err_t found = nvs_get_blob(handle, DASHBOARD_PROFILE_KEYS[i],
                                           existing, &length);
            if (found != ESP_OK || length != sizeof(*existing) ||
                memcmp(existing, &profiles->profiles[i].dashboard,
                       sizeof(*existing)) != 0)
                result = nvs_set_blob(handle, DASHBOARD_PROFILE_KEYS[i],
                                      &profiles->profiles[i].dashboard,
                                      sizeof(profiles->profiles[i].dashboard));
        } else {
            esp_err_t erased = nvs_erase_key(handle,
                                             DASHBOARD_PROFILE_KEYS[i]);
            if (erased != ESP_OK && erased != ESP_ERR_NVS_NOT_FOUND)
                result = erased;
        }
    }

    dashboard_profile_metadata_v5_t metadata = {0};
    metadata.count = profiles->count;
    for (size_t i = 0; i < profiles->count; ++i)
        metadata.network_ids[i] = profiles->profiles[i].network_id;
    if (result == ESP_OK) {
        dashboard_profile_metadata_v5_t stored = {0};
        size_t length = sizeof(stored);
        esp_err_t found = nvs_get_blob(handle, "meta", &stored, &length);
        if (found != ESP_OK || length != sizeof(stored) ||
            memcmp(&stored, &metadata, sizeof(metadata)) != 0)
            result = nvs_set_blob(handle, "meta", &metadata,
                                  sizeof(metadata));
        secure_zero(&stored, sizeof(stored));
    }
    if (result == ESP_OK)
        result = nvs_set_u8(handle, "schema", DASHBOARD_SCHEMA_VERSION);
    if (result == ESP_OK) {
        esp_err_t erased = nvs_erase_key(handle, "profiles");
        if (erased != ESP_OK && erased != ESP_ERR_NVS_NOT_FOUND)
            result = erased;
    }
    if (result == ESP_OK) {
        esp_err_t erased = nvs_erase_key(handle, "registry");
        if (erased != ESP_OK && erased != ESP_ERR_NVS_NOT_FOUND)
            result = erased;
    }
    if (result == ESP_OK) result = nvs_commit(handle);
    if (existing) {
        secure_zero(existing, sizeof(*existing));
        heap_caps_free(existing);
    }
    secure_zero(&metadata, sizeof(metadata));
    nvs_close(handle);
    if (result == ESP_OK) {
        // Reclaim only the obsolete dashboard namespace from default NVS after
        // the dedicated-partition commit is durable. Credentials are untouched.
        nvs_handle_t legacy;
        esp_err_t legacy_result = nvs_open(
            DASHBOARD_NAMESPACE, NVS_READWRITE, &legacy);
        if (legacy_result == ESP_OK) {
            legacy_result = nvs_erase_all(legacy);
            if (legacy_result == ESP_OK) legacy_result = nvs_commit(legacy);
            nvs_close(legacy);
        }
        if (legacy_result != ESP_OK &&
            legacy_result != ESP_ERR_NVS_NOT_FOUND)
            return legacy_result;
    }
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
    else if (result == ESP_OK && schema == 2) {
        panel_device_registry_v2_t legacy = {0};
        length = sizeof(legacy);
        result = nvs_get_blob(handle, "registry", &legacy, &length);
        if (result == ESP_OK && length == sizeof(legacy) &&
            panel_device_registry_migrate_v2(&legacy, registry)) {
            length = sizeof(*registry);
            schema = DEVICE_SCHEMA_VERSION;
        } else if (result == ESP_OK) {
            result = ESP_ERR_INVALID_RESPONSE;
        }
        secure_zero(&legacy, sizeof(legacy));
    } else if (result == ESP_OK && schema == 1) {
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
    if (length != sizeof(*registry)) {
        secure_zero(registry, sizeof(*registry));
        return ESP_ERR_INVALID_SIZE;
    }
    if (!device_registry_valid(registry)) {
        secure_zero(registry, sizeof(*registry));
        return ESP_ERR_INVALID_RESPONSE;
    }
    return ESP_OK;
}

static esp_err_t save_device_registry(const panel_device_registry_t *registry,
                                      bool finish_removal)
{
    if (!device_registry_valid(registry)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t handle;
    esp_err_t result = nvs_open(DEVICE_NAMESPACE, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_u8(handle, "schema", DEVICE_SCHEMA_VERSION);
    if (result == ESP_OK)
        result = nvs_set_blob(handle, "registry", registry,
                              sizeof(*registry));
    if (result == ESP_OK && finish_removal) {
        const esp_err_t erased =
            nvs_erase_key(handle, DEVICE_REMOVE_PENDING_KEY);
        if (erased != ESP_OK && erased != ESP_ERR_NVS_NOT_FOUND)
            result = erased;
    }
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t panel_storage_save_devices(
    const panel_device_registry_t *registry)
{
    return save_device_registry(registry, false);
}

esp_err_t panel_storage_begin_device_removal(const char *hardware_id)
{
    if (!hardware_id ||
        !bounded_string(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1, false))
        return ESP_ERR_INVALID_ARG;
    char existing[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    bool pending = false;
    esp_err_t result = panel_storage_load_pending_device_removal(
        existing, sizeof(existing), &pending);
    if (result != ESP_OK) {
        secure_zero(existing, sizeof(existing));
        return result;
    }
    if (pending) {
        secure_zero(existing, sizeof(existing));
        return ESP_ERR_INVALID_STATE;
    }
    secure_zero(existing, sizeof(existing));
    nvs_handle_t handle;
    result = nvs_open(DEVICE_NAMESPACE, NVS_READWRITE, &handle);
    if (result != ESP_OK) return result;
    result = nvs_set_str(handle, DEVICE_REMOVE_PENDING_KEY, hardware_id);
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t panel_storage_load_pending_device_removal(
    char *hardware_id, size_t capacity, bool *found)
{
    if (!hardware_id || capacity < PANEL_DEVICE_HARDWARE_ID_MAX + 1 || !found)
        return ESP_ERR_INVALID_ARG;
    secure_zero(hardware_id, capacity);
    *found = false;
    nvs_handle_t handle;
    esp_err_t result = nvs_open(DEVICE_NAMESPACE, NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    size_t length = capacity;
    result = nvs_get_str(handle, DEVICE_REMOVE_PENDING_KEY, hardware_id,
                         &length);
    nvs_close(handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK ||
        !bounded_string(hardware_id, capacity, false)) {
        secure_zero(hardware_id, capacity);
        return result == ESP_OK ? ESP_ERR_INVALID_RESPONSE : result;
    }
    *found = true;
    return ESP_OK;
}

esp_err_t panel_storage_cancel_device_removal(void)
{
    nvs_handle_t handle;
    esp_err_t result = nvs_open(DEVICE_NAMESPACE, NVS_READWRITE, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (result != ESP_OK) return result;
    result = nvs_erase_key(handle, DEVICE_REMOVE_PENDING_KEY);
    if (result == ESP_ERR_NVS_NOT_FOUND) result = ESP_OK;
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t panel_storage_finish_device_removal(
    const panel_device_registry_t *registry)
{
    return save_device_registry(registry, true);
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
    char previous_firmware[PANEL_DEVICE_FIRMWARE_MAX + 1] = {0};
    if (target < registry->count)
        strlcpy(previous_firmware, registry->devices[target].firmware,
                sizeof(previous_firmware));
    registry->devices[target] = *credentials;
    if (dashboard_configured)
        registry->devices[target].dashboard_configured = true;
    if (!registry->devices[target].firmware[0] && previous_firmware[0])
        strlcpy(registry->devices[target].firmware, previous_firmware,
                sizeof(registry->devices[target].firmware));
    secure_zero(previous_firmware, sizeof(previous_firmware));

    result = panel_storage_save_devices(registry);
    secure_zero(registry, sizeof(*registry));
    free(registry);
    return result;
}
