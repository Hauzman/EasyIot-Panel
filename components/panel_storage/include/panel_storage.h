#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "easyiot_protocol.h"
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
#define PANEL_DASHBOARD_SELECTION_MAX 6

typedef struct {
    char ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
    char password[PANEL_WIFI_PASSWORD_MAX_LEN + 1];
} panel_wifi_credentials_t;

typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char display_name[PANEL_DEVICE_NAME_MAX + 1];
    char host[PANEL_DEVICE_HOST_MAX + 1];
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
} panel_dashboard_selection_t;

typedef struct {
    size_t count;
    panel_dashboard_selection_t items[PANEL_DASHBOARD_SELECTION_MAX];
} panel_dashboard_registry_t;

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
    uint16_t port;
    bool dashboard_configured;
    size_t dashboard_control_count;
} panel_saved_device_view_t;

panel_dashboard_update_result_t panel_dashboard_replace_device(
    const panel_dashboard_registry_t *current, const char *hardware_id,
    const easyiot_feature_t *features, size_t feature_count,
    panel_dashboard_registry_t *updated);
bool panel_dashboard_contains(const panel_dashboard_registry_t *registry,
                              const char *hardware_id,
                              const char *stable_id);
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
esp_err_t panel_storage_load_devices(panel_device_registry_t *registry);
esp_err_t panel_storage_save_device(
    const panel_device_credentials_t *credentials);
esp_err_t panel_storage_load_dashboard(panel_dashboard_registry_t *registry);
esp_err_t panel_storage_save_dashboard(
    const panel_dashboard_registry_t *registry);

#ifdef __cplusplus
}
#endif
