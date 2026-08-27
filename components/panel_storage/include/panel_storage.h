#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "easyiot_protocol.h"
#include "panel_appearance.h"
#include "panel_display_power.h"
#include "panel_time.h"
#ifdef ESP_PLATFORM
#include "esp_err.h"
#else
typedef int esp_err_t;
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_WIFI_SSID_MAX_LEN 32
#define PANEL_WIFI_PASSWORD_MAX_LEN 64
#define PANEL_DEVICE_CREDENTIAL_MAX 8
#define PANEL_DEVICE_HARDWARE_ID_MAX 32
#define PANEL_DEVICE_USERNAME_MAX 63
#define PANEL_DEVICE_PASSWORD_MAX 63
#define PANEL_DEVICE_HOST_MAX 64
#define PANEL_DEVICE_NAME_MAX 63
#define PANEL_DEVICE_FIRMWARE_MAX 23
#define PANEL_DASHBOARD_SELECTION_MAX 9
#define PANEL_DASHBOARD_PROFILE_MAX 4

typedef struct {
    char ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
    char password[PANEL_WIFI_PASSWORD_MAX_LEN + 1];
} panel_wifi_credentials_t;

typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char display_name[PANEL_DEVICE_NAME_MAX + 1];
    char host[PANEL_DEVICE_HOST_MAX + 1];
    char firmware[PANEL_DEVICE_FIRMWARE_MAX + 1];
    uint16_t port;
    bool dashboard_configured;
    char username[PANEL_DEVICE_USERNAME_MAX + 1];
    char password[PANEL_DEVICE_PASSWORD_MAX + 1];
} panel_device_credentials_t;

typedef struct {
    size_t count;
    panel_device_credentials_t devices[PANEL_DEVICE_CREDENTIAL_MAX];
} panel_device_registry_t;

typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char stable_id[24];
    char display_name[24];
    char family[32];
    char driver[32];
    easyiot_feature_kind_t kind;
    bool milestone_binary_control;
    bool presentation_verified;
    // One-based fixed 3x3 dashboard cell. Zero is accepted only while
    // migrating older compact-order records and is normalized before save.
    uint8_t slot;
} panel_dashboard_selection_t;

typedef struct {
    size_t count;
    panel_dashboard_selection_t items[PANEL_DASHBOARD_SELECTION_MAX];
} panel_dashboard_registry_t;

typedef struct {
    uint64_t network_id;
    panel_dashboard_registry_t dashboard;
} panel_dashboard_profile_t;

typedef struct {
    // Dashboard schema v1-v3 did not record a network identity. Entries are
    // kept here until an authenticated board is observed on a real network;
    // only then can they be assigned without guessing home versus office.
    panel_dashboard_registry_t unassigned;
    size_t count;
    panel_dashboard_profile_t profiles[PANEL_DASHBOARD_PROFILE_MAX];
} panel_dashboard_profile_store_t;

typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char stable_id[24];
    uint8_t slot;
} panel_dashboard_order_item_t;

typedef enum {
    PANEL_DASHBOARD_UPDATE_OK,
    PANEL_DASHBOARD_UPDATE_INVALID,
    PANEL_DASHBOARD_UPDATE_CAPACITY,
} panel_dashboard_update_result_t;

typedef struct {
    bool saved;
    bool dashboard_configured;
    size_t dashboard_control_count;
} panel_device_management_summary_t;

typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char display_name[PANEL_DEVICE_NAME_MAX + 1];
    char host[PANEL_DEVICE_HOST_MAX + 1];
    char firmware[PANEL_DEVICE_FIRMWARE_MAX + 1];
    uint16_t port;
    bool dashboard_configured;
    size_t dashboard_control_count;
} panel_saved_device_view_t;

panel_dashboard_update_result_t panel_dashboard_replace_device(
    const panel_dashboard_registry_t *current, const char *hardware_id,
    const easyiot_feature_t *features, size_t feature_count,
    panel_dashboard_registry_t *updated);
panel_dashboard_update_result_t panel_dashboard_reorder(
    const panel_dashboard_registry_t *current,
    const panel_dashboard_order_item_t *order, size_t order_count,
    panel_dashboard_registry_t *updated);
bool panel_dashboard_contains(const panel_dashboard_registry_t *registry,
                              const char *hardware_id,
                              const char *stable_id);
bool panel_dashboard_normalize_slots(panel_dashboard_registry_t *registry);
bool panel_dashboard_selection_feature(
    const panel_dashboard_selection_t *selection,
    easyiot_feature_t *feature);
bool panel_dashboard_refresh_presentations(
    const panel_dashboard_registry_t *current, const char *hardware_id,
    const easyiot_feature_t *features, size_t feature_count,
    panel_dashboard_registry_t *updated, bool *changed);
bool panel_dashboard_profile_store_valid(
    const panel_dashboard_profile_store_t *store);
bool panel_dashboard_profile_get(const panel_dashboard_profile_store_t *store,
                                 uint64_t network_id,
                                 panel_dashboard_registry_t *dashboard);
bool panel_device_registry_remove(
    const panel_device_registry_t *current, const char *hardware_id,
    panel_device_registry_t *updated, bool *removed);
bool panel_dashboard_profile_remove_device(
    const panel_dashboard_profile_store_t *current, const char *hardware_id,
    panel_dashboard_profile_store_t *updated, bool *removed);
panel_dashboard_update_result_t panel_dashboard_profile_set(
    const panel_dashboard_profile_store_t *current, uint64_t network_id,
    const panel_dashboard_registry_t *dashboard,
    panel_dashboard_profile_store_t *updated);
panel_dashboard_update_result_t panel_dashboard_profile_claim_device(
    const panel_dashboard_profile_store_t *current, uint64_t network_id,
    const char *hardware_id, panel_dashboard_profile_store_t *updated,
    bool *changed);
bool panel_device_management_summary(
    const panel_device_registry_t *devices,
    const panel_dashboard_registry_t *dashboard, const char *hardware_id,
    panel_device_management_summary_t *summary);
size_t panel_saved_device_views(
    const panel_device_registry_t *devices,
    const panel_dashboard_registry_t *dashboard,
    panel_saved_device_view_t *views, size_t capacity);

esp_err_t panel_storage_init(void);
esp_err_t panel_storage_load_wifi(panel_wifi_credentials_t *credentials,
                                  bool *found);
esp_err_t panel_storage_save_wifi(const panel_wifi_credentials_t *credentials);
esp_err_t panel_storage_clear_wifi(void);
esp_err_t panel_storage_load_color_scheme(panel_color_scheme_t *scheme,
                                          bool *found);
esp_err_t panel_storage_save_color_scheme(panel_color_scheme_t scheme);
esp_err_t panel_storage_load_display_timeout(panel_display_timeout_t *timeout,
                                             bool *found);
esp_err_t panel_storage_save_display_timeout(panel_display_timeout_t timeout);
esp_err_t panel_storage_load_timezone(panel_timezone_t *timezone, bool *found);
esp_err_t panel_storage_save_timezone(panel_timezone_t timezone);
esp_err_t panel_storage_load_devices(panel_device_registry_t *registry);
esp_err_t panel_storage_save_devices(
    const panel_device_registry_t *registry);
esp_err_t panel_storage_save_device(
    const panel_device_credentials_t *credentials);
esp_err_t panel_storage_begin_device_removal(const char *hardware_id);
esp_err_t panel_storage_load_pending_device_removal(
    char *hardware_id, size_t capacity, bool *found);
esp_err_t panel_storage_cancel_device_removal(void);
esp_err_t panel_storage_finish_device_removal(
    const panel_device_registry_t *registry);
esp_err_t panel_storage_load_dashboard_profiles(
    panel_dashboard_profile_store_t *profiles);
esp_err_t panel_storage_save_dashboard_profiles(
    const panel_dashboard_profile_store_t *profiles);

#ifdef __cplusplus
}
#endif
