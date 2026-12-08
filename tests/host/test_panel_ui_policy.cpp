#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "panel_ui_policy.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    uint16_t port = 0;
    require(panel_ui_parse_port("80", &port) && port == 80,
            "HTTP port 80 must parse");
    require(panel_ui_parse_port("65535", &port) && port == 65535,
            "maximum TCP port must parse");
    require(!panel_ui_parse_port(nullptr, &port), "null port must fail");
    require(!panel_ui_parse_port("", &port), "empty port must fail");
    require(!panel_ui_parse_port("0", &port), "zero port must fail");
    require(!panel_ui_parse_port("65536", &port),
            "out-of-range port must fail");
    require(!panel_ui_parse_port("80x", &port),
            "non-numeric port must fail");

    const panel_session_status_t live =
        panel_ui_session_status(EASYIOT_SESSION_LIVE_ONLINE);
    require(std::strcmp(live.text, "LIVE") == 0 &&
                live.role == PANEL_STATUS_HEALTHY,
            "live SSE must render as healthy LIVE");
    const panel_session_status_t refreshed =
        panel_ui_session_status(EASYIOT_SESSION_CONFIG_REFRESHED);
    require(std::strcmp(refreshed.text, "LIVE") == 0 &&
                refreshed.role == PANEL_STATUS_HEALTHY,
            "metadata refresh must preserve healthy LIVE status");
    const panel_session_status_t reconnecting =
        panel_ui_session_status(EASYIOT_SESSION_LIVE_RECONNECTING);
    require(std::strcmp(reconnecting.text, "RECONNECTING") == 0 &&
                reconnecting.role == PANEL_STATUS_WARNING,
            "reconnecting SSE must remain an explicit warning");
    const panel_session_status_t pending =
        panel_ui_session_status(EASYIOT_SESSION_COMMAND_PENDING);
    require(std::strcmp(pending.text, "LIVE") == 0 &&
                pending.role == PANEL_STATUS_HEALTHY,
            "normal command confirmation must not replace the live status");
    const panel_session_status_t unconfirmed =
        panel_ui_session_status(EASYIOT_SESSION_COMMAND_UNCONFIRMED);
    require(std::strcmp(unconfirmed.text, "UNCONFIRMED") == 0 &&
                unconfirmed.role == PANEL_STATUS_ERROR,
            "unconfirmed command must never look successful");
    const panel_session_status_t auth =
        panel_ui_session_status(EASYIOT_SESSION_AUTH_FAILED);
    require(std::strcmp(auth.text, "AUTH FAILED") == 0 &&
                auth.role == PANEL_STATUS_ERROR,
            "authentication failure must remain explicit");
    const panel_session_status_t busy =
        panel_ui_session_status(EASYIOT_SESSION_BUSY);
    const panel_session_status_t capacity =
        panel_ui_session_status(EASYIOT_SESSION_CAPACITY_REACHED);
    require(std::strcmp(busy.text, "BUSY") == 0 &&
                std::strcmp(capacity.text, "LIMIT") == 0 &&
                busy.role == PANEL_STATUS_WARNING &&
                capacity.role == PANEL_STATUS_WARNING,
            "device busy and panel capacity need distinct warning labels");
    const panel_session_status_t offline =
        panel_ui_session_status(EASYIOT_SESSION_OFFLINE);
    require(std::strcmp(offline.text, "OFFLINE") == 0 &&
                offline.role == PANEL_STATUS_NEUTRAL,
            "offline must not be displayed as healthy");
    const panel_session_status_t timeout =
        panel_ui_session_status(EASYIOT_SESSION_TIMEOUT);
    require(std::strcmp(timeout.text, "TIMEOUT") == 0 &&
                timeout.role == PANEL_STATUS_WARNING,
            "transport timeout must remain distinct and retryable");
    const panel_session_status_t name_error =
        panel_ui_session_status(EASYIOT_SESSION_NAME_RESOLUTION_FAILED);
    require(std::strcmp(name_error.text, "NAME ERROR") == 0 &&
                name_error.role == PANEL_STATUS_ERROR,
            "name resolution failure must remain explicit");
    const panel_session_status_t refused =
        panel_ui_session_status(EASYIOT_SESSION_CONNECTION_REFUSED);
    require(std::strcmp(refused.text, "REFUSED") == 0 &&
                refused.role == PANEL_STATUS_ERROR,
            "connection refusal must remain explicit");
    const panel_session_status_t unsupported =
        panel_ui_session_status(EASYIOT_SESSION_UNSUPPORTED_FEATURES);
    require(std::strcmp(unsupported.text, "UNSUPPORTED") == 0 &&
                unsupported.role == PANEL_STATUS_WARNING,
            "valid boards without supported features need their own status");
    const panel_session_status_t config_error =
        panel_ui_session_status(EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR);
    const panel_session_status_t stream_error =
        panel_ui_session_status(EASYIOT_SESSION_PROTOCOL_ERROR);
    require(std::strcmp(config_error.text, "CONFIG ERROR") == 0 &&
                std::strcmp(stream_error.text, "STREAM ERROR") == 0 &&
                config_error.role == PANEL_STATUS_ERROR &&
                stream_error.role == PANEL_STATUS_ERROR,
            "config parsing and live-stream failures must remain distinct");
    require(std::strcmp(panel_ui_wifi_state_text(PANEL_WIFI_ONLINE),
                        "ONLINE") == 0,
            "online Wi-Fi diagnostics must be explicit");
    require(std::strcmp(panel_ui_wifi_state_text(PANEL_WIFI_AUTH_FAILED),
                        "AUTH FAILED") == 0,
            "Wi-Fi authentication failure must remain categorized");
    require(std::strcmp(panel_ui_wifi_issue_text(PANEL_WIFI_ISSUE_LINK_LOST),
                        "LINK LOST") == 0,
            "link loss must have a credential-safe diagnostic label");
    require(std::strcmp(
                panel_ui_wifi_issue_text(PANEL_WIFI_ISSUE_CREDENTIAL_STORAGE),
                "STORAGE") == 0,
            "credential persistence failure must not expose credential data");
    require(std::strcmp(panel_ui_session_issue_text(
                            EASYIOT_SESSION_ISSUE_NAME_RESOLUTION),
                        "NAME ERROR") == 0 &&
                std::strcmp(panel_ui_session_issue_text(
                                EASYIOT_SESSION_ISSUE_CONNECTION_REFUSED),
                            "REFUSED") == 0,
            "local diagnostics must expose safe categorized failures");
    require(std::strcmp(panel_ui_session_issue_text(
                            EASYIOT_SESSION_ISSUE_NONE),
                        "NONE") == 0,
            "an error-free local session history must remain explicit");
    require(std::strcmp(panel_ui_session_issue_text(
                            EASYIOT_SESSION_ISSUE_BUSY),
                        "DEVICE BUSY") == 0 &&
                std::strcmp(panel_ui_session_issue_text(
                                EASYIOT_SESSION_ISSUE_CAPACITY),
                            "PANEL LIMIT") == 0,
            "diagnostics must identify whether the board or panel is busy");
    char uptime[24];
    require(panel_ui_format_uptime(0, uptime, sizeof(uptime)) &&
                std::strcmp(uptime, "0h 00m") == 0,
            "zero uptime must use the compact hours/minutes format");
    require(panel_ui_format_uptime(3U * 3600U + 7U * 60U + 59U,
                                   uptime, sizeof(uptime)) &&
                std::strcmp(uptime, "3h 07m") == 0,
            "uptime must discard seconds and zero-pad minutes");
    char uptime_too_small[4] = "bad";
    require(!panel_ui_format_uptime(3600, uptime_too_small,
                                    sizeof(uptime_too_small)) &&
                uptime_too_small[0] == '\0',
            "uptime formatting must fail closed for small buffers");
    require(panel_ui_device_row_visible(true, true, false),
            "Add board must show a newly discovered board");
    require(!panel_ui_device_row_visible(true, true, true),
            "Add board must not repeat an already saved board");
    require(!panel_ui_device_row_visible(true, false, true),
            "Add board must not show a saved board missing from discovery");
    require(panel_ui_device_row_visible(false, false, true),
            "My boards must retain an undiscovered saved board");
    require(!panel_ui_device_row_visible(false, true, false),
            "My boards must not show an unsaved discovery");
    easyiot_discovered_device_t rows[2]{};
    std::strcpy(rows[0].hardware_id, "board-a");
    std::strcpy(rows[1].hardware_id, "board-b");
    char confirmed_id[sizeof(rows[0].hardware_id)]{};
    std::strcpy(confirmed_id, rows[0].hardware_id);
    require(panel_ui_device_index_by_id(rows, 2, confirmed_id) == 0,
            "a confirmation must locate its selected board");
    const easyiot_discovered_device_t first = rows[0];
    rows[0] = rows[1];
    rows[1] = first;
    require(panel_ui_device_index_by_id(rows, 2, confirmed_id) == 1,
            "reordering the list must not retarget a confirmation");
    require(panel_ui_device_index_by_id(rows, 1, confirmed_id) == SIZE_MAX &&
                panel_ui_device_index_by_id(rows, 2, "") == SIZE_MAX &&
                panel_ui_device_index_by_id(nullptr, 2, confirmed_id) == SIZE_MAX,
            "removed, unidentified, or missing boards must fail closed");
    require(panel_ui_saved_board_visible(true, true, false,
                                         PANEL_STATUS_NEUTRAL, false),
            "a discovered saved board must be visible by default");
    require(panel_ui_saved_board_visible(true, false, true,
                                         PANEL_STATUS_HEALTHY, false),
            "an authenticated saved board must be visible without mDNS");
    require(!panel_ui_saved_board_visible(true, false, true,
                                          PANEL_STATUS_WARNING, false),
            "a reconnecting saved board must be hidden by default");
    require(panel_ui_saved_board_visible(true, false, false,
                                         PANEL_STATUS_NEUTRAL, true),
            "the management override must expose offline saved boards");
    require(!panel_ui_saved_board_visible(false, true, true,
                                          PANEL_STATUS_HEALTHY, true),
            "the saved-board view must never include unsaved discoveries");
    require(panel_ui_login_event_matches("board-a", "board-a",
                                         EASYIOT_SESSION_CONFIG_READY, false),
            "the selected board's foreground event must update login");
    require(!panel_ui_login_event_matches("board-a", "board-a", EASYIOT_SESSION_LIVE_UPDATE, false) &&
            !panel_ui_login_event_matches("board-a", "board-a", EASYIOT_SESSION_COMMAND_CONFIRMED, false) &&
            !panel_ui_login_event_matches("board-a", "board-a", EASYIOT_SESSION_CONFIG_READY, true),
            "background updates from the same board must leave its login form alone");
    require(!panel_ui_login_event_matches("board-a", "board-b",
                                          EASYIOT_SESSION_CONFIG_READY, false),
            "another board must not update the selected login view");
    require(!panel_ui_login_event_matches("board-a", "",
                                          EASYIOT_SESSION_AUTHENTICATING, false),
            "an unidentified event must not impersonate a selected board");
    require(panel_ui_login_event_matches("", "verified-board",
                                         EASYIOT_SESSION_CONFIG_READY, false),
            "manual endpoint login must accept its foreground verified identity");
    require(panel_ui_login_event_matches("", "",
                                         EASYIOT_SESSION_AUTHENTICATING, false),
            "manual endpoint login must accept unidentified foreground progress");
    require(!panel_ui_login_event_matches("", "another-board",
                                          EASYIOT_SESSION_LIVE_RECONNECTING,
                                          false),
            "an identified live session must not alter manual endpoint login");
    require(!panel_ui_login_event_matches("", "restored-board",
                                          EASYIOT_SESSION_CONFIG_READY, true),
            "automatic restore must not impersonate a manual endpoint login");
    require(!panel_ui_login_event_matches(nullptr, "board-a",
                                          EASYIOT_SESSION_CONFIG_READY, false) &&
                !panel_ui_login_event_matches("board-a", nullptr,
                                              EASYIOT_SESSION_CONFIG_READY,
                                              false),
            "missing login identity inputs must fail closed");
    require(panel_ui_config_opens_feature_selection(false, false, 1),
            "foreground config must open dashboard feature selection");
    require(!panel_ui_config_opens_feature_selection(false, true, 1),
            "automatic restore must never open feature selection");
    require(!panel_ui_config_opens_feature_selection(true, false, 1),
            "metadata refresh must never open feature selection");
    require(!panel_ui_config_opens_feature_selection(false, false, 0),
            "a board without supported features cannot open selection");

    bool bulk_selection[5] = {true, true, true, true, true};
    require(panel_ui_select_all(bulk_selection, 5, 3) == 3 &&
                bulk_selection[0] && bulk_selection[1] &&
                bulk_selection[2] && !bulk_selection[3] &&
                !bulk_selection[4],
            "bulk selection must stop at the available dashboard capacity");
    require(panel_ui_select_all(bulk_selection, 2, 9) == 2 &&
                bulk_selection[0] && bulk_selection[1],
            "bulk selection must select every feature when capacity allows");
    require(panel_ui_select_all(bulk_selection, 5, 0) == 0 &&
                !bulk_selection[0] && !bulk_selection[1] &&
                !bulk_selection[2] && !bulk_selection[3] &&
                !bulk_selection[4],
            "zero capacity must clear every bulk selection");
    bool mixed[] = {false, false, false, true, true};
    require(panel_ui_select_all(mixed, 5, 3) == 3 && mixed[0] && !mixed[1] &&
                !mixed[2] && mixed[3] && mixed[4],
            "filling available slots must preserve the user's existing choices");
    require(panel_ui_select_all(mixed, 5, 3) == 3 && mixed[3] && mixed[4],
            "filling a full selection again must preserve it");
    require(panel_ui_select_all(nullptr, 0, 9) == 0,
            "an empty bulk selection may omit storage");
    require(panel_ui_select_all(nullptr, 1, 9) == 0,
            "missing bulk-selection storage must fail closed");

    require(panel_ui_wifi_open_home(PANEL_WIFI_SETUP_PROGRESS, false, true, PANEL_WIFI_ONLINE),
            "a successful connection must leave the progress page even on the same network");
    require(!panel_ui_wifi_open_home(PANEL_WIFI_SETUP_CREDENTIALS, true, true, PANEL_WIFI_ONLINE),
            "background reconnection must preserve an editable replacement network");
    require(panel_ui_wifi_open_home(PANEL_WIFI_SETUP_METHODS, true, false, PANEL_WIFI_ONLINE),
            "first successful provisioning should open Home");
    require(!panel_ui_wifi_open_home(PANEL_WIFI_SETUP_PROGRESS, false, true, PANEL_WIFI_AUTH_FAILED),
            "a failed connection must allow correcting its password");
    require(!panel_ui_wifi_connect_enabled(PANEL_WIFI_CONNECTING),
            "an explicit connection attempt must reject duplicate submits");
    require(panel_ui_wifi_connect_enabled(PANEL_WIFI_RECONNECTING),
            "automatic reconnect must allow replacement credentials");
    require(panel_ui_wifi_connect_enabled(PANEL_WIFI_AUTH_FAILED),
            "authentication failure must allow a corrected password");
    require(panel_ui_wifi_keyboard_hidden(PANEL_WIFI_SETUP_PROGRESS,
                                          PANEL_WIFI_RECONNECTING),
            "progress reconnect must leave the change-network action visible");
    require(!panel_ui_wifi_keyboard_hidden(PANEL_WIFI_SETUP_CREDENTIALS,
                                           PANEL_WIFI_RECONNECTING),
            "background reconnect must not dismiss active credential entry");
    require(!panel_ui_wifi_keyboard_hidden(PANEL_WIFI_SETUP_CREDENTIALS,
                                           PANEL_WIFI_AUTH_FAILED),
            "authentication failure must expose password correction");
    require(!panel_ui_wifi_keyboard_hidden(PANEL_WIFI_SETUP_CREDENTIALS,
                                           PANEL_WIFI_ONLINE),
            "background recovery must not dismiss replacement credentials");
    require(panel_ui_wifi_keyboard_hidden(PANEL_WIFI_SETUP_PROGRESS,
                                          PANEL_WIFI_ONLINE),
            "confirmed progress may dismiss credential input");
    require(!panel_ui_wifi_scan_select_enabled(0),
            "an empty scan must not leave a stale selection enabled");
    require(panel_ui_wifi_scan_select_enabled(1),
            "a non-empty scan must allow selection");
    require(panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_METHODS, PANEL_WIFI_ONLINE, true, false, false) &&
            panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_SCAN, PANEL_WIFI_ONLINE, true, false, false),
            "Wi-Fi browsing and finished scan results follow the Home timer");
    require(!panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_METHODS, PANEL_WIFI_FAILED, false, false, false) &&
            !panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_METHODS, PANEL_WIFI_ONLINE, true, true, false) &&
            !panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_SCAN, PANEL_WIFI_SCANNING, true, false, false) &&
            !panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_SCAN, PANEL_WIFI_ONLINE, true, false, true) &&
            !panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_CREDENTIALS, PANEL_WIFI_ONLINE, true, false, false) &&
            !panel_ui_wifi_can_idle_return(PANEL_WIFI_SETUP_PROGRESS, PANEL_WIFI_CONNECTING, true, false, false),
            "setup, portal, active scan, open picker, password and connection progress stay visible");
    require(panel_ui_wifi_methods_need_refresh(PANEL_WIFI_SETUP_METHODS,
                                               false, true),
            "starting the phone portal must refresh visible setup methods");
    require(panel_ui_wifi_methods_need_refresh(PANEL_WIFI_SETUP_METHODS,
                                               true, false),
            "stopping the phone portal must hide stale setup credentials");
    require(!panel_ui_wifi_methods_need_refresh(PANEL_WIFI_SETUP_SCAN,
                                                false, true),
            "portal start must not discard an active touchscreen scan page");
    require(!panel_ui_wifi_methods_need_refresh(PANEL_WIFI_SETUP_METHODS,
                                                true, true),
            "unchanged portal state must not rebuild setup methods");
    require(panel_ui_wifi_page_after_state(PANEL_WIFI_SETUP_METHODS,
                                           PANEL_WIFI_RECONNECTING) ==
                PANEL_WIFI_SETUP_PROGRESS,
            "startup reconnect must show interruptible progress");
    require(panel_ui_wifi_page_after_state(PANEL_WIFI_SETUP_PROGRESS,
                                           PANEL_WIFI_AUTH_FAILED) ==
                PANEL_WIFI_SETUP_CREDENTIALS,
            "authentication failure must return to credential correction");
    require(panel_ui_wifi_page_after_state(PANEL_WIFI_SETUP_SCAN,
                                           PANEL_WIFI_FAILED) ==
                PANEL_WIFI_SETUP_SCAN,
            "scan failure must remain on the scan page for rescan");
    require(panel_ui_wifi_page_after_state(PANEL_WIFI_SETUP_PROGRESS,
                                           PANEL_WIFI_UNCONFIGURED) ==
                PANEL_WIFI_SETUP_METHODS,
            "forgotten credentials must return to setup methods");
    require(panel_ui_wifi_change_network_page() == PANEL_WIFI_SETUP_SCAN,
            "change network must open scan instead of manual credentials");
    return 0;
}
