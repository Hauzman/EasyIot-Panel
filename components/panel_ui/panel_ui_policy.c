#include "panel_ui_policy.h"

#include <stdio.h>
#include <string.h>

bool panel_ui_parse_port(const char *text, uint16_t *port)
{
    if (!text || !text[0] || !port) return false;
    uint32_t value = 0;
    for (const char *cursor = text; *cursor; ++cursor) {
        if (*cursor < '0' || *cursor > '9') return false;
        value = (value * 10U) + (uint32_t)(*cursor - '0');
        if (value > UINT16_MAX) return false;
    }
    if (value == 0) return false;
    *port = (uint16_t)value;
    return true;
}

panel_session_status_t panel_ui_session_status(easyiot_session_state_t state)
{
    switch (state) {
    case EASYIOT_SESSION_CONFIG_READY:
    case EASYIOT_SESSION_CONFIG_REFRESHED:
    case EASYIOT_SESSION_COMMAND_CONFIRMED:
    case EASYIOT_SESSION_LIVE_ONLINE:
    case EASYIOT_SESSION_LIVE_UPDATE:
        return (panel_session_status_t){"LIVE", PANEL_STATUS_HEALTHY};
    case EASYIOT_SESSION_AUTHENTICATING:
    case EASYIOT_SESSION_LIVE_CONNECTING:
        return (panel_session_status_t){"CONNECTING", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_COMMAND_PENDING:
        return (panel_session_status_t){"LIVE", PANEL_STATUS_HEALTHY};
    case EASYIOT_SESSION_LIVE_RECONNECTING:
        return (panel_session_status_t){"RECONNECTING", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_BUSY:
        return (panel_session_status_t){"BUSY", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_CAPACITY_REACHED:
        return (panel_session_status_t){"LIMIT", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_OFFLINE:
        return (panel_session_status_t){"OFFLINE", PANEL_STATUS_NEUTRAL};
    case EASYIOT_SESSION_TIMEOUT:
        return (panel_session_status_t){"TIMEOUT", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_NAME_RESOLUTION_FAILED:
        return (panel_session_status_t){"NAME ERROR", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_CONNECTION_REFUSED:
        return (panel_session_status_t){"REFUSED", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_AUTH_FAILED:
        return (panel_session_status_t){"AUTH FAILED", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_COMMAND_UNCONFIRMED:
        return (panel_session_status_t){"UNCONFIRMED", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_HTTP_ERROR:
        return (panel_session_status_t){"HTTP ERROR", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_RESPONSE_TOO_LARGE:
        return (panel_session_status_t){"RESPONSE ERROR", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_IDENTITY_MISMATCH:
        return (panel_session_status_t){"WRONG DEVICE", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_UNSUPPORTED_FEATURES:
        return (panel_session_status_t){"UNSUPPORTED", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR:
        return (panel_session_status_t){"CONFIG ERROR", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_PROTOCOL_ERROR:
    default:
        return (panel_session_status_t){"STREAM ERROR", PANEL_STATUS_ERROR};
    }
}

const char *panel_ui_wifi_state_text(panel_wifi_state_t state)
{
    switch (state) {
    case PANEL_WIFI_UNCONFIGURED: return "SETUP";
    case PANEL_WIFI_SCANNING: return "SCANNING";
    case PANEL_WIFI_CONNECTING: return "CONNECTING";
    case PANEL_WIFI_ONLINE: return "ONLINE";
    case PANEL_WIFI_RECONNECTING: return "RECONNECTING";
    case PANEL_WIFI_AUTH_FAILED: return "AUTH FAILED";
    case PANEL_WIFI_FAILED: return "ERROR";
    default: return "UNKNOWN";
    }
}

const char *panel_ui_wifi_issue_text(panel_wifi_issue_t issue)
{
    switch (issue) {
    case PANEL_WIFI_ISSUE_NONE: return "NONE";
    case PANEL_WIFI_ISSUE_AUTHENTICATION: return "AUTHENTICATION";
    case PANEL_WIFI_ISSUE_LINK_LOST: return "LINK LOST";
    case PANEL_WIFI_ISSUE_CONNECT_START: return "CONNECT START";
    case PANEL_WIFI_ISSUE_SCAN: return "SCAN";
    case PANEL_WIFI_ISSUE_CREDENTIAL_STORAGE: return "STORAGE";
    case PANEL_WIFI_ISSUE_RETRY_SCHEDULING: return "RETRY TIMER";
    case PANEL_WIFI_ISSUE_SETUP_PORTAL: return "SETUP PORTAL";
    default: return "UNKNOWN";
    }
}

const char *panel_ui_session_issue_text(easyiot_session_issue_t issue)
{
    switch (issue) {
    case EASYIOT_SESSION_ISSUE_NONE: return "NONE";
    case EASYIOT_SESSION_ISSUE_AUTHENTICATION: return "AUTHENTICATION";
    case EASYIOT_SESSION_ISSUE_BUSY: return "DEVICE BUSY";
    case EASYIOT_SESSION_ISSUE_CAPACITY: return "PANEL LIMIT";
    case EASYIOT_SESSION_ISSUE_OFFLINE: return "OFFLINE";
    case EASYIOT_SESSION_ISSUE_TIMEOUT: return "TIMEOUT";
    case EASYIOT_SESSION_ISSUE_NAME_RESOLUTION: return "NAME ERROR";
    case EASYIOT_SESSION_ISSUE_CONNECTION_REFUSED: return "REFUSED";
    case EASYIOT_SESSION_ISSUE_HTTP: return "HTTP ERROR";
    case EASYIOT_SESSION_ISSUE_RESPONSE: return "RESPONSE ERROR";
    case EASYIOT_SESSION_ISSUE_PROTOCOL: return "PROTOCOL ERROR";
    case EASYIOT_SESSION_ISSUE_UNSUPPORTED: return "UNSUPPORTED";
    case EASYIOT_SESSION_ISSUE_IDENTITY: return "WRONG DEVICE";
    case EASYIOT_SESSION_ISSUE_COMMAND_UNCONFIRMED: return "UNCONFIRMED";
    case EASYIOT_SESSION_ISSUE_LIVE_UPDATE: return "LIVE UPDATE";
    default: return "UNKNOWN";
    }
}

bool panel_ui_format_uptime(uint32_t total_seconds, char *output,
                            size_t output_size)
{
    if (!output || output_size == 0) return false;
    const uint32_t hours = total_seconds / 3600U;
    const uint32_t minutes = (total_seconds % 3600U) / 60U;
    const int written = snprintf(output, output_size, "%luh %02lum",
                                 (unsigned long)hours,
                                 (unsigned long)minutes);
    if (written < 0 || (size_t)written >= output_size) {
        output[0] = '\0';
        return false;
    }
    return true;
}

size_t panel_ui_device_index_by_id(const easyiot_discovered_device_t *devices,
                                   size_t device_count, const char *hardware_id)
{
    if (!devices || !hardware_id || !hardware_id[0]) return SIZE_MAX;
    for (size_t index = 0; index < device_count; ++index)
        if (strcmp(devices[index].hardware_id, hardware_id) == 0) return index;
    return SIZE_MAX;
}

bool panel_ui_device_row_visible(bool discover_view, bool discovered,
                                 bool saved)
{
    /* Add board is exclusively for new local discoveries. Saved boards remain
     * available in My boards even when they are not currently found. */
    return discover_view ? discovered && !saved : saved;
}

bool panel_ui_saved_board_visible(bool saved, bool discovered,
                                  bool session_known,
                                  panel_status_role_t session_role,
                                  bool show_offline_saved)
{
    if (!saved) return false;
    if (show_offline_saved) return true;
    return discovered ||
           (session_known && session_role == PANEL_STATUS_HEALTHY);
}

bool panel_ui_login_event_matches(const char *selected_hardware_id,
                                  const char *event_hardware_id,
                                  easyiot_session_state_t state,
                                  bool automatic_restore)
{
    if (!selected_hardware_id || !event_hardware_id || automatic_restore) return false;
    switch (state) {
    case EASYIOT_SESSION_LIVE_CONNECTING:
    case EASYIOT_SESSION_LIVE_ONLINE:
    case EASYIOT_SESSION_LIVE_UPDATE:
    case EASYIOT_SESSION_LIVE_RECONNECTING:
    case EASYIOT_SESSION_COMMAND_PENDING:
    case EASYIOT_SESSION_COMMAND_CONFIRMED:
    case EASYIOT_SESSION_COMMAND_UNCONFIRMED:
    case EASYIOT_SESSION_CONFIG_REFRESHED:
        return false;
    default:
        break;
    }

    /* A discovered/saved board has a stable identity before login, so only its
     * events may alter that login view. A manual endpoint has no verified
     * identity until /config returns; accept only the foreground request and
     * never let an automatic dashboard restore impersonate it. */
    if (selected_hardware_id[0])
        return event_hardware_id[0] &&
               strcmp(selected_hardware_id, event_hardware_id) == 0;
    return !event_hardware_id[0] || state == EASYIOT_SESSION_CONFIG_READY;
}

bool panel_ui_config_opens_feature_selection(bool metadata_refresh,
                                             bool automatic_restore,
                                             size_t dashboard_feature_count)
{
    return !metadata_refresh && !automatic_restore &&
           dashboard_feature_count > 0;
}

size_t panel_ui_select_all(bool *selection, size_t feature_count,
                           size_t selection_limit)
{
    if (!selection && feature_count > 0) return 0;
    size_t selected_count = 0;
    for (size_t i = 0; i < feature_count; ++i) {
        if (!selection[i]) continue;
        if (selected_count < selection_limit) ++selected_count;
        else selection[i] = false;
    }
    for (size_t i = 0; i < feature_count && selected_count < selection_limit; ++i) {
        if (selection[i]) continue;
        selection[i] = true;
        ++selected_count;
    }
    return selected_count;
}

bool panel_ui_wifi_connect_enabled(panel_wifi_state_t state)
{
    /* Automatic retry must remain interruptible by replacement credentials. */
    return state != PANEL_WIFI_CONNECTING;
}

bool panel_ui_wifi_open_home(panel_wifi_setup_page_t page, bool home_requested,
                             bool can_return_home, panel_wifi_state_t state)
{
    if (page == PANEL_WIFI_SETUP_PROGRESS && state == PANEL_WIFI_ONLINE)
        return true;
    if (page == PANEL_WIFI_SETUP_CREDENTIALS && can_return_home)
        return false;
    return home_requested;
}

bool panel_ui_wifi_keyboard_hidden(panel_wifi_setup_page_t page,
                                   panel_wifi_state_t state)
{
    /* An old saved network may recover while replacement credentials are being
     * entered. That background success must not steal focus or erase input. */
    if (state == PANEL_WIFI_ONLINE)
        return page == PANEL_WIFI_SETUP_PROGRESS;
    return page == PANEL_WIFI_SETUP_PROGRESS &&
           (state == PANEL_WIFI_CONNECTING ||
            state == PANEL_WIFI_RECONNECTING);
}

bool panel_ui_wifi_scan_select_enabled(uint8_t access_point_count)
{
    return access_point_count > 0;
}

bool panel_ui_wifi_can_idle_return(panel_wifi_setup_page_t page, panel_wifi_state_t state,
                                   bool from_settings, bool portal_active, bool picker_open)
{
    if (!from_settings || portal_active || picker_open) return false;
    return page == PANEL_WIFI_SETUP_METHODS ||
           (page == PANEL_WIFI_SETUP_SCAN && state != PANEL_WIFI_SCANNING);
}

bool panel_ui_wifi_methods_need_refresh(panel_wifi_setup_page_t page,
                                        bool previous_portal_active,
                                        bool portal_active)
{
    return page == PANEL_WIFI_SETUP_METHODS &&
           previous_portal_active != portal_active;
}

panel_wifi_setup_page_t panel_ui_wifi_page_after_state(
    panel_wifi_setup_page_t current, panel_wifi_state_t state)
{
    if (current == PANEL_WIFI_SETUP_METHODS &&
        (state == PANEL_WIFI_CONNECTING ||
         state == PANEL_WIFI_RECONNECTING))
        return PANEL_WIFI_SETUP_PROGRESS;
    if (current == PANEL_WIFI_SETUP_PROGRESS &&
        (state == PANEL_WIFI_AUTH_FAILED || state == PANEL_WIFI_FAILED))
        return PANEL_WIFI_SETUP_CREDENTIALS;
    if (state == PANEL_WIFI_UNCONFIGURED &&
        current == PANEL_WIFI_SETUP_PROGRESS)
        return PANEL_WIFI_SETUP_METHODS;
    return current;
}

panel_wifi_setup_page_t panel_ui_wifi_change_network_page(void)
{
    return PANEL_WIFI_SETUP_SCAN;
}
