#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "easyiot_discovery.h"
#include "easyiot_session.h"
#include "panel_wifi_state.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_UI_BOARD_UPDATE_IDLE,
    PANEL_UI_BOARD_UPDATE_SENDING,
    PANEL_UI_BOARD_UPDATE_VERIFYING,
    PANEL_UI_BOARD_UPDATE_UPDATED,
    PANEL_UI_BOARD_UPDATE_FAILED,
    PANEL_UI_BOARD_UPDATE_UNCONFIRMED,
    PANEL_UI_BOARD_UPDATE_OTHER_VERSION,
    PANEL_UI_BOARD_UPDATE_BUSY,
} panel_ui_board_update_state_t;

typedef enum {
    PANEL_STATUS_NEUTRAL,
    PANEL_STATUS_HEALTHY,
    PANEL_STATUS_WARNING,
    PANEL_STATUS_ERROR,
} panel_status_role_t;

typedef struct {
    const char *text;
    panel_status_role_t role;
} panel_session_status_t;

typedef enum {
    PANEL_WIFI_SETUP_METHODS,
    PANEL_WIFI_SETUP_SCAN,
    PANEL_WIFI_SETUP_CREDENTIALS,
    PANEL_WIFI_SETUP_PROGRESS,
} panel_wifi_setup_page_t;

bool panel_ui_parse_port(const char *text, uint16_t *port);
panel_session_status_t panel_ui_session_status(easyiot_session_state_t state);
const char *panel_ui_wifi_state_text(panel_wifi_state_t state);
const char *panel_ui_wifi_issue_text(panel_wifi_issue_t issue);
const char *panel_ui_session_issue_text(easyiot_session_issue_t issue);
bool panel_ui_format_uptime(uint32_t total_seconds, char *output,
                            size_t output_size);
bool panel_ui_device_row_visible(bool discover_view, bool discovered,
                                 bool saved);
size_t panel_ui_device_index_by_id(const easyiot_discovered_device_t *devices,
                                   size_t device_count, const char *hardware_id);
bool panel_ui_saved_board_visible(bool saved, bool discovered,
                                  bool session_known,
                                  panel_status_role_t session_role,
                                  bool show_offline_saved);
bool panel_ui_login_event_matches(const char *selected_hardware_id,
                                  const char *event_hardware_id,
                                  easyiot_session_state_t state,
                                  bool automatic_restore);
bool panel_ui_config_opens_feature_selection(bool metadata_refresh,
                                             bool automatic_restore,
                                             size_t dashboard_feature_count);
size_t panel_ui_select_all(bool *selection, size_t feature_count,
                           size_t selection_limit);
bool panel_ui_wifi_connect_enabled(panel_wifi_state_t state);
bool panel_ui_wifi_open_home(panel_wifi_setup_page_t page, bool home_requested,
                             bool can_return_home, panel_wifi_state_t state);
bool panel_ui_wifi_keyboard_hidden(panel_wifi_setup_page_t page,
                                   panel_wifi_state_t state);
bool panel_ui_wifi_scan_select_enabled(uint8_t access_point_count);
bool panel_ui_wifi_can_idle_return(panel_wifi_setup_page_t page, panel_wifi_state_t state,
                                   bool from_settings, bool portal_active, bool picker_open);
bool panel_ui_wifi_methods_need_refresh(panel_wifi_setup_page_t page,
                                        bool previous_portal_active,
                                        bool portal_active);
panel_wifi_setup_page_t panel_ui_wifi_page_after_state(
    panel_wifi_setup_page_t current, panel_wifi_state_t state);
panel_wifi_setup_page_t panel_ui_wifi_change_network_page(void);

#ifdef __cplusplus
}
#endif
