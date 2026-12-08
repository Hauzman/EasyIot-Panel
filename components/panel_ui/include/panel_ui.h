#pragma once

#include "easyiot_discovery.h"
#include "easyiot_protocol.h"
#include "easyiot_session.h"
#include "panel_wifi.h"
#include "panel_storage.h"
#include "panel_startup.h"
#include "panel_environment.h"
#include "panel_updates.h"
#include "panel_ui_policy.h"
#include "panel_board_batch_policy.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *firmware_version;
    uint32_t uptime_seconds;
    uint32_t internal_free_bytes;
    uint32_t internal_largest_block_bytes;
    uint32_t internal_task_stack_headroom_bytes;
    uint32_t internal_task_min_headroom_bytes;
    char internal_task_min_name[16];
    uint8_t internal_task_count;
    size_t active_sessions;
    size_t saved_devices;
    size_t dashboard_controls;
    panel_wifi_state_t wifi_state;
    uint32_t wifi_reconnect_count;
    panel_wifi_issue_t wifi_last_issue;
    uint8_t wifi_saved_network_count;
    uint32_t local_reconnect_count;
    uint32_t local_busy_recovery_count;
    easyiot_session_issue_t local_last_issue;
    panel_environment_link_state_t environment_link_state;
    uint8_t environment_fresh_kind_count;
    bool verbose_enabled;
} panel_ui_diagnostics_t;

typedef struct {
    bool saved;
    bool dashboard_configured;
    size_t dashboard_control_count;
} panel_ui_device_summary_t;

typedef enum {
    PANEL_UI_DASHBOARD_SAVE_QUEUED,
    PANEL_UI_DASHBOARD_SAVE_CAPACITY,
    PANEL_UI_DASHBOARD_SAVE_BUSY,
    PANEL_UI_DASHBOARD_SAVE_INVALID,
} panel_ui_dashboard_save_request_t;

typedef struct {
    void (*scan_requested)(void *context);
    void (*device_scan_requested)(void *context);
    bool (*saved_device_login_requested)(
        const easyiot_discovered_device_t *device, void *context);
    bool (*device_summary_requested)(const char *hardware_id,
                                     panel_ui_device_summary_t *summary,
                                     void *context);
    size_t (*saved_devices_requested)(panel_saved_device_view_t *devices,
                                      size_t capacity, void *context);
    panel_ui_dashboard_save_request_t (*saved_device_remove_requested)(
        const char *hardware_id, void *context);
    bool (*device_login_requested)(
        const easyiot_discovered_device_t *device, const char *username,
        const char *password, void *context);
    void (*device_session_release_requested)(const char *hardware_id,
                                             void *context);
    void (*device_control_requested)(const char *hardware_id,
                                     const char *stable_id,
                                     int32_t requested_state, void *context);
    panel_ui_dashboard_save_request_t (*dashboard_selection_saved)(
        const char *hardware_id, const easyiot_feature_t *features,
        size_t feature_count, void *context);
    panel_ui_dashboard_save_request_t (*dashboard_order_saved)(
        const panel_dashboard_order_item_t *order, size_t order_count,
        void *context);
    void (*diagnostics_requested)(void *context);
    void (*board_release_requested)(const char *hardware_id, const char *advertised,
                                    panel_board_offer_t *offer);
    bool (*refresh_board_releases)(bool scan_network);
    bool (*prepare_saved_board_check)(const easyiot_discovered_device_t *device);
    panel_board_check_t (*check_board_release)(const char *id, panel_board_check_offer_t *offer);
    bool (*discovered_board_update_available)(const char *installed, const char *mcu);
    bool (*board_update_requested)(const char *id, const char *installed, const char *target,
                                   const char *expected_variant);
    panel_ui_board_update_state_t (*board_update_status)(const char *id);
    bool (*release_check_requested)(void *context);
    bool (*install_release)(const panel_update_result_t *release);
    bool (*color_scheme_requested)(panel_color_scheme_t scheme,
                                   void *context);
    bool (*display_settings_requested)(panel_display_settings_t settings,
                                      void *context);
    bool (*timezone_requested)(panel_timezone_t timezone, void *context);
    bool (*connect_requested)(const char *ssid, const char *password,
                              void *context);
    void (*forget_requested)(uint64_t network_id, void *context);
    void *context;
} panel_ui_actions_t;

#define PANEL_UI_DASHBOARD_CONTROL_MAX 9

void panel_ui_set_actions(const panel_ui_actions_t *actions);
void panel_ui_apply_diagnostics(const panel_ui_diagnostics_t *snapshot);
// Call under the UI lock when delivering a profile-specific storage result.
bool panel_ui_uses_network(uint64_t network_id);
void panel_ui_set_dashboard_available(bool available);
void panel_ui_set_color_scheme(panel_color_scheme_t scheme);
void panel_ui_set_display_settings(panel_display_settings_t settings);
void panel_ui_set_timezone(panel_timezone_t timezone);
size_t panel_ui_restore_dashboard_cache(
    const panel_dashboard_registry_t *registry);
void panel_ui_create_device_discovery(const panel_ui_actions_t *actions);
void panel_ui_create_settings(const panel_ui_actions_t *actions);
void panel_ui_create_startup(const char *firmware_version);
void panel_ui_apply_startup_stage(panel_startup_stage_t stage);
typedef enum {
    PANEL_WIFI_VIEW_KEEP,
    PANEL_WIFI_VIEW_HOME,
    PANEL_WIFI_VIEW_SETUP,
} panel_wifi_view_t;
void panel_ui_show_wifi_request_error(const char *detail);
void panel_ui_apply_wifi_event(const panel_wifi_event_t *event, panel_wifi_view_t destination);
void panel_ui_apply_update_result(const panel_update_result_t *result);
void panel_ui_apply_discovery_event(const easyiot_discovery_event_t *event);
void panel_ui_apply_session_event(const easyiot_session_event_t *event);
void panel_ui_apply_environment_event(const panel_environment_event_t *event);
void panel_ui_merge_dashboard(const char *hardware_id,
                              const easyiot_feature_t *features,
                              size_t feature_count);
void panel_ui_refresh_dashboard(const char *hardware_id,
                                const easyiot_feature_t *features,
                                size_t feature_count);
void panel_ui_show_device_features(const char *hardware_id,
                                   const char *device_name,
                                   const easyiot_feature_t *features,
                                   size_t feature_count,
                                   bool selection_configured,
                                   size_t selection_limit);
void panel_ui_apply_dashboard_save_result(
    const char *hardware_id, const easyiot_feature_t *features,
    size_t feature_count, bool saved, const char *detail);
void panel_ui_apply_saved_device_remove_result(
    const char *hardware_id, bool removed, const char *detail);
void panel_ui_apply_dashboard_order_save_result(bool saved,
                                                const char *detail);
void panel_ui_apply_color_scheme_result(panel_color_scheme_t scheme,
                                        bool saved, const char *detail);
void panel_ui_apply_display_settings_result(panel_display_settings_t settings,
                                           bool saved, const char *detail);
void panel_ui_apply_timezone_result(panel_timezone_t timezone,
                                    bool saved, const char *detail);

#ifdef __cplusplus
}
#endif
