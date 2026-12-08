#include "panel_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "lvgl.h"
#include "dashboard_layout.h"
#include "dashboard_model.h"
#include "panel_confirm_dialog.h"
#include "panel_arrange_view.h"
#include "panel_dashboard_view.h"
#include "panel_devices_view.h"
#include "panel_device_metadata.h"
#include "panel_board_batch.h"
#include "panel_device_setup_view.h"
#include "panel_feature_selector_view.h"
#include "panel_diagnostics_view.h"
#include "panel_display_settings_view.h"
#include "panel_navigation_view.h"
#include "panel_settings_view.h"
#include "panel_sensor_graph_view.h"
#include "panel_time_settings_view.h"
#include "panel_updates_view.h"
#include "panel_wifi_setup_view.h"
#include "panel_theme.h"
#include "panel_startup_view.h"
#include "panel_ui_policy.h"
#include "panel_ui_widgets.h"

#define COLOR_BACKGROUND PANEL_COLOR_BACKGROUND
#define COLOR_PANEL PANEL_COLOR_SURFACE
#define COLOR_PANEL_RAISED PANEL_COLOR_SURFACE_RAISED
#define COLOR_LINE PANEL_COLOR_DIVIDER
#define COLOR_TEXT PANEL_COLOR_TEXT
#define COLOR_MUTED PANEL_COLOR_MUTED
#define COLOR_BRAND PANEL_COLOR_BRAND
#define COLOR_OK PANEL_COLOR_HEALTHY
#define COLOR_WARNING PANEL_COLOR_WARNING
#define COLOR_ERROR PANEL_COLOR_ERROR
#define COLOR_INFO PANEL_COLOR_INFO

enum {
    SCREEN_WIDTH = 480,
    PAGE_MARGIN = 16,
    PAGE_WIDTH = SCREEN_WIDTH - (PAGE_MARGIN * 2),
    DEVICE_LIST_MAX = EASYIOT_DISCOVERY_MAX + PANEL_DEVICE_CREDENTIAL_MAX,
};

static panel_ui_actions_t s_actions;
typedef enum {
    VIEW_STARTUP,
    VIEW_WIFI_SETUP,
    VIEW_DEVICE_DISCOVERY,
    VIEW_MANUAL_ENDPOINT,
    VIEW_BOARD_DETAIL,
    VIEW_BOARD_UPDATES,
    VIEW_DEVICE_LOGIN,
    VIEW_DEVICE_FEATURES,
    VIEW_DASHBOARD,
    VIEW_DASHBOARD_ARRANGE,
    VIEW_SENSOR_GRAPH,
    VIEW_SETTINGS,
    VIEW_DISPLAY_SETTINGS,
    VIEW_TIME_SETTINGS,
    VIEW_UPDATES,
    VIEW_DIAGNOSTICS,
} panel_view_t;

typedef struct {
    char hardware_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
    easyiot_feature_t feature;
    uint8_t slot;
    panel_dashboard_tile_handles_t tile;
    bool session_blocked;
    bool command_pending;
    panel_status_role_t session_role;
    easyiot_session_state_t session_state;
    bool has_temperature;
    bool has_humidity;
    float temperature;
    float humidity;
} dashboard_control_t;

static panel_view_t s_view;
static lv_obj_t *s_status_badge;
static lv_obj_t *s_status_detail;
static lv_obj_t *s_network_dropdown;
static lv_obj_t *s_ssid_input;
static lv_obj_t *s_password_input;
static lv_obj_t *s_username_input;
static lv_obj_t *s_host_input;
static bool s_host_letter_keyboard;
static bool s_login_from_manual;
static lv_obj_t *s_address_mode_label;
static lv_obj_t *s_port_input;
static lv_obj_t *s_connect_button;
static lv_obj_t *s_forget_button;
static lv_obj_t *s_keyboard;
static lv_obj_t *s_device_list;
static lv_obj_t *s_device_rescan;
static panel_board_row_firmware_t s_board_row_firmware[DEVICE_LIST_MAX];
static panel_board_detail_handles_t s_board_detail;
static panel_board_offer_t s_board_update_confirmation;
static lv_timer_t *s_board_release_timer;
static lv_obj_t *s_session_badge;
static panel_dashboard_environment_handles_t s_environment_handles;
static panel_dashboard_environment_t s_environment;
static panel_dashboard_order_item_t
    s_arrange_original_order[PANEL_UI_DASHBOARD_CONTROL_MAX];
static size_t s_arrange_original_count;
static bool s_arrange_dirty;
static bool s_arrange_saving;
static size_t s_arrange_drag_index = SIZE_MAX;
static lv_point_t s_arrange_grab_offset;
static uint8_t s_arrange_hover_slot;
static panel_arrange_view_handles_t s_arrange_handles;
static panel_wifi_access_point_t s_access_points[PANEL_WIFI_SCAN_RESULT_MAX];
static uint8_t s_access_point_count;
static easyiot_discovered_device_t s_devices[DEVICE_LIST_MAX];
static bool s_device_discovered[DEVICE_LIST_MAX];
static easyiot_discovered_device_t s_selected_device;
static bool s_selected_discovered;
static size_t s_device_count;
static easyiot_discovery_state_t s_discovery_state = EASYIOT_DISCOVERY_RESULTS;
static dashboard_control_t
    s_dashboard_controls[PANEL_UI_DASHBOARD_CONTROL_MAX];
static size_t s_dashboard_control_count;
static bool s_dashboard_redraw_due;
static bool s_dashboard_wifi_online;
static uint64_t s_current_network_id;
static bool s_dashboard_available;
static bool s_dashboard_opened;
static panel_color_scheme_t s_color_scheme = PANEL_COLOR_SCHEME_DARK;
static lv_obj_t *s_appearance_detail;
static bool s_appearance_pending;
static lv_obj_t *s_theme_button;
static panel_display_settings_t s_display_settings;
static lv_timer_t *s_menu_timer;
static lv_timer_t *s_diagnostics_timer;
static panel_diagnostics_handles_t s_diagnostics;
static uint32_t s_menu_entered_at;
static bool s_display_settings_pending;
static panel_display_settings_handles_t s_display_handles;
static panel_updates_view_handles_t s_updates_handles;
static panel_update_result_t s_update_result;
static lv_timer_t *s_release_check_timer;
static uint32_t s_last_update_result_tick;
enum {
    RELEASE_INITIAL_DELAY_MS = 30000,
    RELEASE_RETRY_MS = 15 * 60 * 1000,
    RELEASE_REFRESH_MS = 24 * 60 * 60 * 1000,
};
static lv_obj_t *s_firmware_label;

typedef struct {
    char hardware_id[sizeof(((dashboard_control_t *)0)->hardware_id)];
    char feature_id[sizeof(((easyiot_feature_t *)0)->id)];
    lv_coord_t values[PANEL_SENSOR_GRAPH_SAMPLES];
    size_t count;
    size_t next;
    uint64_t activity;
} sensor_history_t;

static sensor_history_t s_sensor_history[PANEL_UI_DASHBOARD_CONTROL_MAX];
static sensor_history_t s_local_temperature_history;
static uint64_t s_sensor_activity;
static sensor_history_t *s_open_sensor_history;
static panel_sensor_graph_view_t s_sensor_graph;
static panel_timezone_t s_timezone = PANEL_TIMEZONE_UTC;
static bool s_timezone_pending;
static panel_time_settings_handles_t s_time_handles;
static char s_feature_device_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
static EXT_RAM_BSS_ATTR easyiot_feature_t s_feature_options[EASYIOT_FEATURE_MAX];
static panel_feature_selector_handles_t s_feature_view;
static bool s_feature_selected[EASYIOT_FEATURE_MAX];
static size_t s_feature_option_count;
static bool s_feature_configured;
static bool s_feature_initial[EASYIOT_FEATURE_MAX];
static size_t s_feature_selection_limit;
static bool s_board_list_from_settings;
static panel_devices_tab_t s_devices_tab = PANEL_DEVICES_TAB_DISCOVER;
static bool s_show_offline_saved;
static lv_coord_t s_board_list_scroll;
static lv_obj_t *s_navigation_overlay;
static lv_obj_t *s_confirmation_overlay;
static bool s_confirming_panel_install;
static char s_confirmation_board_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
static char s_pending_saved_device_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
static panel_wifi_setup_page_t s_wifi_setup_page = PANEL_WIFI_SETUP_METHODS;
static bool s_use_scanned_ssid;
static bool s_wifi_credentials_from_scan;
static uint8_t s_wifi_selected_index;
static uint64_t s_forget_network_id;
static char s_wifi_selected_ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
static bool s_wifi_opened_from_settings;
static panel_wifi_state_t s_wifi_state;
static char s_wifi_status_detail[sizeof(((panel_wifi_event_t *)0)->detail)];
static bool s_wifi_portal_active;
static char s_wifi_portal_ssid[PANEL_WIFI_PORTAL_SSID_MAX + 1];
static char s_wifi_portal_code[PANEL_WIFI_PORTAL_CODE_MAX + 1];

static void create_dashboard_view(void);
static void create_arrange_view(bool capture_original);
static void navigation_add_board_event(lv_event_t *event);
static void navigation_my_boards_event(lv_event_t *event);
static void merge_dashboard(const char *hardware_id,
                            const easyiot_feature_t *features,
                            size_t feature_count, bool navigate);

static bool dashboard_device_session_status(
    const char *hardware_id, panel_session_status_t *status)
{
    if (!hardware_id || !hardware_id[0] || !status) return false;
    bool found = false;
    unsigned strongest = 0;
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        const dashboard_control_t *control = &s_dashboard_controls[index];
        if (strcmp(control->hardware_id, hardware_id) != 0) continue;
        const panel_session_status_t candidate =
            panel_ui_session_status(control->session_state);
        unsigned priority = 1;
        if (candidate.role == PANEL_STATUS_ERROR) priority = 4;
        else if (candidate.role == PANEL_STATUS_WARNING) priority = 3;
        else if (candidate.role == PANEL_STATUS_NEUTRAL) priority = 2;
        if (!found || priority > strongest) {
            *status = candidate;
            strongest = priority;
        }
        found = true;
    }
    return found;
}

void panel_ui_set_actions(const panel_ui_actions_t *actions)
{
    if (actions) s_actions = *actions;
}

bool panel_ui_uses_network(uint64_t network_id)
{
    return network_id && network_id == s_current_network_id;
}

void panel_ui_set_dashboard_available(bool available)
{
    s_dashboard_available = available;
}

void panel_ui_set_color_scheme(panel_color_scheme_t scheme)
{
    if (!panel_color_scheme_valid(scheme)) return;
    s_color_scheme = scheme;
    panel_theme_set_color_scheme(scheme);
}

static void return_idle_menu(lv_timer_t *timer);

void panel_ui_set_display_settings(panel_display_settings_t settings)
{
    if (!panel_display_settings_valid(settings)) return;
    s_display_settings = settings;
    s_menu_entered_at = lv_tick_get();
    if (settings.menu == PANEL_MENU_TIMEOUT_OFF) {
        if (s_menu_timer) lv_timer_pause(s_menu_timer);
    } else if (s_menu_timer) {
        lv_timer_resume(s_menu_timer);
    } else {
        s_menu_timer = lv_timer_create(return_idle_menu, 250, NULL);
    }
}

void panel_ui_set_timezone(panel_timezone_t timezone)
{
    if (panel_timezone_valid(timezone)) s_timezone = timezone;
}

size_t panel_ui_restore_dashboard_cache(
    const panel_dashboard_registry_t *registry)
{
    memset(s_dashboard_controls, 0, sizeof(s_dashboard_controls));
    s_dashboard_control_count = 0;
    if (!registry || registry->count > PANEL_UI_DASHBOARD_CONTROL_MAX)
        return 0;
    for (size_t index = 0;
         index < registry->count &&
         s_dashboard_control_count < PANEL_UI_DASHBOARD_CONTROL_MAX;
         ++index) {
        easyiot_feature_t feature = {0};
        if (!panel_dashboard_selection_feature(&registry->items[index],
                                               &feature))
            continue;
        dashboard_control_t *control =
            &s_dashboard_controls[s_dashboard_control_count++];
        strlcpy(control->hardware_id, registry->items[index].hardware_id,
                sizeof(control->hardware_id));
        control->feature = feature;
        control->slot = registry->items[index].slot;
        control->session_blocked = true;
        control->session_role = PANEL_STATUS_NEUTRAL;
        control->session_state = EASYIOT_SESSION_OFFLINE;
    }
    return s_dashboard_control_count;
}

static bool dashboard_has_saved_controls(void)
{
    return s_dashboard_available || s_dashboard_control_count > 0;
}

static bool dashboard_return_available(void)
{
    return s_dashboard_opened || dashboard_has_saved_controls();
}

static bool dropdown_matches_saved(lv_obj_t *dropdown, uint16_t saved)
{
    return dropdown && !lv_dropdown_is_open(dropdown) &&
           lv_dropdown_get_selected(dropdown) == saved;
}

static bool menu_can_return_home(void)
{
    switch (s_view) {
    case VIEW_DASHBOARD:
        return s_navigation_overlay != NULL;
    case VIEW_WIFI_SETUP:
        return panel_ui_wifi_can_idle_return(s_wifi_setup_page, s_wifi_state,
            s_wifi_opened_from_settings, s_wifi_portal_active,
            s_network_dropdown && lv_dropdown_is_open(s_network_dropdown));
    case VIEW_DEVICE_DISCOVERY:
        return s_devices_tab == PANEL_DEVICES_TAB_DASHBOARD ||
               s_discovery_state != EASYIOT_DISCOVERY_SCANNING;
    case VIEW_TIME_SETTINGS:
        return !s_timezone_pending && dropdown_matches_saved(s_time_handles.timezone, s_timezone);
    case VIEW_DISPLAY_SETTINGS:
        return !s_display_settings_pending &&
               dropdown_matches_saved(s_display_handles.timeout, s_display_settings.screen) &&
               dropdown_matches_saved(s_display_handles.menu_timeout, s_display_settings.menu);
    case VIEW_DEVICE_FEATURES:
        if (!s_feature_configured || !s_feature_view.apply ||
            lv_obj_has_state(s_feature_view.apply, LV_STATE_DISABLED)) return false;
        return (!s_feature_view.range || !lv_dropdown_is_open(s_feature_view.range)) &&
               !memcmp(s_feature_selected, s_feature_initial,
                       s_feature_option_count * sizeof(s_feature_selected[0]));
    case VIEW_UPDATES:
        return s_update_result.state != PANEL_UPDATE_CHECKING;
    case VIEW_BOARD_UPDATES:
        return !panel_board_batch_check_pending();
    case VIEW_SETTINGS:
    case VIEW_BOARD_DETAIL:
    case VIEW_DIAGNOSTICS:
        return true;
    case VIEW_STARTUP:
    case VIEW_MANUAL_ENDPOINT:
    case VIEW_DEVICE_LOGIN:
    case VIEW_DASHBOARD_ARRANGE:
    case VIEW_SENSOR_GRAPH:
        return false;
    }
    return false;
}

static void return_idle_menu(lv_timer_t *timer)
{
    (void)timer;
    const uint32_t timeout_ms = 1000U * panel_menu_timeout_seconds(s_display_settings.menu);
    if (!menu_can_return_home() || !dashboard_return_available() || s_confirmation_overlay ||
        s_appearance_pending || s_pending_saved_device_id[0] || panel_board_batch_active() ||
        s_update_result.state == PANEL_UPDATE_DOWNLOADING ||
        s_update_result.state == PANEL_UPDATE_VERIFYING ||
        s_update_result.state == PANEL_UPDATE_RESTARTING) {
        s_menu_entered_at = lv_tick_get();
        return;
    }
    if (!timeout_ms || lv_tick_elaps(s_menu_entered_at) < timeout_ms ||
        lv_disp_get_inactive_time(NULL) < timeout_ms) return;
    if (s_actions.board_update_status && s_actions.board_update_status(NULL) == PANEL_UI_BOARD_UPDATE_BUSY) {
        s_menu_entered_at = lv_tick_get();
        return;
    }
    create_dashboard_view();
}

static bool dashboard_control_visible(const dashboard_control_t *control)
{
    if (!control) return false;
    // Keep a timed-out control visible while the session retries.
    const bool hide_board = control->session_state != EASYIOT_SESSION_TIMEOUT &&
                            easyiot_session_state_is_unreachable(control->session_state);
    return dashboard_control_should_render(s_dashboard_wifi_online, hide_board);
}

static size_t dashboard_visible_control_count(void)
{
    size_t count = 0;
    for (size_t index = 0; index < s_dashboard_control_count; ++index)
        if (dashboard_control_visible(&s_dashboard_controls[index])) ++count;
    return count;
}

static bool dashboard_has_hidden_offline(void)
{
    return dashboard_visible_control_count() < s_dashboard_control_count;
}

static void update_dashboard_health_badge(void)
{
    if (!s_session_badge) return;
    if (!dashboard_has_saved_controls()) {
        lv_obj_add_flag(s_session_badge, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    size_t healthy = 0, warning = 0, error = 0, neutral = 0;
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        switch (s_dashboard_controls[index].session_role) {
        case PANEL_STATUS_HEALTHY: ++healthy; break;
        case PANEL_STATUS_WARNING: ++warning; break;
        case PANEL_STATUS_ERROR: ++error; break;
        case PANEL_STATUS_NEUTRAL:
        default: ++neutral; break;
        }
    }
    const dashboard_health_t health = dashboard_health_for_counts(
        healthy, warning, error, neutral);
    panel_dashboard_view_set_health(s_session_badge, health,
                                    dashboard_has_hidden_offline());
}

static void clear_view_handles(void)
{
    s_menu_entered_at = lv_tick_get();
    s_dashboard_redraw_due = false;
    s_status_badge = NULL;
    s_status_detail = NULL;
    s_network_dropdown = NULL;
    s_ssid_input = NULL;
    s_password_input = NULL;
    s_username_input = NULL;
    s_host_input = NULL;
    s_port_input = NULL;
    s_address_mode_label = NULL;
    s_connect_button = NULL;
    s_forget_button = NULL;
    s_keyboard = NULL;
    s_device_list = NULL;
    s_device_rescan = NULL;
    if (s_diagnostics_timer) lv_timer_del(s_diagnostics_timer);
    s_diagnostics_timer = NULL;
    memset(&s_board_detail, 0, sizeof(s_board_detail));
    memset(&s_board_update_confirmation, 0, sizeof(s_board_update_confirmation));
    memset(s_board_row_firmware, 0, sizeof(s_board_row_firmware));
    if (s_board_release_timer) lv_timer_del(s_board_release_timer);
    s_board_release_timer = NULL;
    panel_startup_view_reset();
    s_session_badge = NULL;
    memset(&s_environment_handles, 0, sizeof(s_environment_handles));
    memset(&s_feature_view, 0, sizeof(s_feature_view));
    s_navigation_overlay = NULL;
    s_confirmation_overlay = NULL;
    s_confirming_panel_install = false;
    s_appearance_detail = NULL;
    s_theme_button = NULL;
    memset(&s_arrange_handles, 0, sizeof(s_arrange_handles));
    s_arrange_drag_index = SIZE_MAX;
    memset(&s_time_handles, 0, sizeof(s_time_handles));
    memset(&s_display_handles, 0, sizeof(s_display_handles));
    memset(&s_updates_handles, 0, sizeof(s_updates_handles));
    s_firmware_label = NULL;
    s_open_sensor_history = NULL;
    memset(&s_sensor_graph, 0, sizeof(s_sensor_graph));
    s_confirmation_board_id[0] = '\0';
    s_forget_network_id = 0;
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        memset(&s_dashboard_controls[index].tile, 0,
               sizeof(s_dashboard_controls[index].tile));
    }
}

void panel_ui_create_startup(const char *firmware_version)
{
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_STARTUP;
    panel_theme_apply_screen(screen);

    panel_startup_view_create(firmware_version);
}

void panel_ui_apply_startup_stage(panel_startup_stage_t stage)
{
    if (s_view != VIEW_STARTUP) return;
    panel_startup_view_apply(stage);
}

static bool dashboard_command_pending(void)
{
    for (size_t i = 0; i < s_dashboard_control_count; ++i)
        if (s_dashboard_controls[i].command_pending) return true;
    return false;
}

static void refresh_actuator_interactivity(void)
{
    const bool busy = dashboard_command_pending();
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        if (!s_dashboard_controls[index].feature.milestone_binary_control)
            continue;
        panel_dashboard_tile_handles_t *tile =
            &s_dashboard_controls[index].tile;
        if (!tile->card) continue;
        const bool disabled = busy || !s_dashboard_wifi_online ||
                              s_dashboard_controls[index].session_blocked ||
                              s_dashboard_controls[index].session_state == EASYIOT_SESSION_TIMEOUT;
        panel_dashboard_view_set_tile_enabled(tile, !disabled);
    }
}

static const char *unreachable_tile_text(easyiot_session_state_t state)
{
    switch (state) {
    case EASYIOT_SESSION_TIMEOUT: return "Timed out";
    case EASYIOT_SESSION_NAME_RESOLUTION_FAILED: return "Name not found";
    case EASYIOT_SESSION_CONNECTION_REFUSED: return "Connection refused";
    case EASYIOT_SESSION_OFFLINE:
    default: return "Offline";
    }
}

static uint32_t unreachable_tile_color(easyiot_session_state_t state)
{
    if (state == EASYIOT_SESSION_TIMEOUT) return COLOR_WARNING;
    if (state == EASYIOT_SESSION_OFFLINE) return COLOR_MUTED;
    return COLOR_ERROR;
}

static void render_dashboard_control_state(dashboard_control_t *control)
{
    if (!control || !control->tile.card) return;
    const easyiot_session_state_t state = control->session_state;
    const bool exceptional =
        state == EASYIOT_SESSION_COMMAND_UNCONFIRMED ||
        state == EASYIOT_SESSION_HTTP_ERROR ||
        state == EASYIOT_SESSION_AUTH_FAILED ||
        state == EASYIOT_SESSION_BUSY ||
        state == EASYIOT_SESSION_CAPACITY_REACHED ||
        easyiot_session_state_is_unreachable(state) ||
        state == EASYIOT_SESSION_UNSUPPORTED_FEATURES ||
        state == EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR ||
        state == EASYIOT_SESSION_PROTOCOL_ERROR;
    const bool reconnecting =
        state == EASYIOT_SESSION_LIVE_CONNECTING ||
        state == EASYIOT_SESSION_LIVE_RECONNECTING;
    if (easyiot_feature_is_climate_sensor(&control->feature)) {
        const char *status = "Waiting for data";
        uint32_t color =
            (control->has_temperature || control->has_humidity)
                ? COLOR_OK
                : COLOR_INFO;
        bool show_values = true;
        if (state == EASYIOT_SESSION_AUTH_FAILED) {
            status = "Authentication failed";
            color = COLOR_ERROR;
            show_values = false;
        } else if (state == EASYIOT_SESSION_BUSY) {
            status = "Busy";
            color = COLOR_WARNING;
            show_values = false;
        } else if (state == EASYIOT_SESSION_CAPACITY_REACHED) {
            status = "Panel limit";
            color = COLOR_WARNING;
            show_values = false;
        } else if (easyiot_session_state_is_unreachable(state)) {
            status = unreachable_tile_text(state);
            color = unreachable_tile_color(state);
            show_values = false;
        } else if (state == EASYIOT_SESSION_UNSUPPORTED_FEATURES) {
            status = "Unsupported";
            color = COLOR_WARNING;
            show_values = false;
        } else if (state == EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR) {
            status = "Config error";
            color = COLOR_ERROR;
            show_values = false;
        } else if (state == EASYIOT_SESSION_PROTOCOL_ERROR) {
            status = "Stream error";
            color = COLOR_ERROR;
            show_values = false;
        }
        panel_dashboard_view_update_climate(
            &control->tile, show_values && control->has_temperature,
            control->temperature, show_values && control->has_humidity,
            control->humidity, status, color, exceptional);
    } else {
        const bool is_on = control->feature.numeric_state == 100;
        uint32_t color = is_on ? COLOR_BRAND : COLOR_MUTED;
        const char *action = is_on ? "On" : "Off";
        if (state == EASYIOT_SESSION_COMMAND_UNCONFIRMED) {
            color = COLOR_ERROR;
            action = "Unconfirmed";
        } else if (state == EASYIOT_SESSION_HTTP_ERROR) {
            color = COLOR_ERROR;
            action = "Request failed";
        } else if (state == EASYIOT_SESSION_AUTH_FAILED) {
            color = COLOR_ERROR;
            action = "Authentication failed";
        } else if (state == EASYIOT_SESSION_BUSY) {
            color = COLOR_WARNING;
            action = "Busy";
        } else if (state == EASYIOT_SESSION_CAPACITY_REACHED) {
            color = COLOR_WARNING;
            action = "Panel limit";
        } else if (easyiot_session_state_is_unreachable(state)) {
            color = unreachable_tile_color(state);
            action = unreachable_tile_text(state);
        } else if (state == EASYIOT_SESSION_UNSUPPORTED_FEATURES) {
            color = COLOR_WARNING;
            action = "Unsupported";
        } else if (state == EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR) {
            color = COLOR_ERROR;
            action = "Config error";
        } else if (state == EASYIOT_SESSION_PROTOCOL_ERROR) {
            color = COLOR_ERROR;
            action = "Stream error";
        }
        panel_dashboard_view_update_tile(&control->tile, is_on, action,
                                         color, exceptional);
    }
    panel_dashboard_view_set_tile_activity(&control->tile, reconnecting,
                                           control->command_pending);
}

static void keyboard_event(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        if (s_ssid_input != NULL)
            lv_obj_clear_state(s_ssid_input, LV_STATE_FOCUSED);
        if (s_password_input != NULL)
            lv_obj_clear_state(s_password_input, LV_STATE_FOCUSED);
        if (s_username_input != NULL)
            lv_obj_clear_state(s_username_input, LV_STATE_FOCUSED);
        if (s_host_input != NULL)
            lv_obj_clear_state(s_host_input, LV_STATE_FOCUSED);
        if (s_port_input != NULL)
            lv_obj_clear_state(s_port_input, LV_STATE_FOCUSED);
    }
}

static void show_input_keyboard(lv_obj_t *input)
{
    lv_keyboard_mode_t mode = LV_KEYBOARD_MODE_TEXT_LOWER;
    if (input == s_port_input) mode = LV_KEYBOARD_MODE_NUMBER;
    else if (input == s_host_input && !s_host_letter_keyboard)
        mode = LV_KEYBOARD_MODE_USER_1;
    lv_keyboard_set_mode(s_keyboard, mode);
    lv_keyboard_set_textarea(s_keyboard, input);
    lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_keyboard);
}

static void input_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_PRESSED)
        show_input_keyboard(lv_event_get_target(event));
}

static void manual_address_mode_event(lv_event_t *event)
{
    (void)event;
    s_host_letter_keyboard = !s_host_letter_keyboard;
    lv_label_set_text(s_address_mode_label, s_host_letter_keyboard ? "Use numbers" : "Use letters");
    show_input_keyboard(s_host_input);
}

static void dropdown_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED ||
        !s_network_dropdown) return;
}

static void scan_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED &&
        s_actions.scan_requested != NULL) {
        s_access_point_count = 0;
        memset(s_access_points, 0, sizeof(s_access_points));
        if (s_network_dropdown) {
            lv_dropdown_set_options(s_network_dropdown, "Scanning...");
            lv_label_set_text(s_status_detail, "Searching for networks");
        }
        if (s_connect_button)
            lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
        s_actions.scan_requested(s_actions.context);
    }
}

static void render_wifi_setup(void);

static void wifi_method_scan_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    s_wifi_setup_page = panel_ui_wifi_change_network_page();
    render_wifi_setup();
    scan_event(event);
}

static void wifi_method_manual_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    s_wifi_selected_ssid[0] = '\0';
    s_use_scanned_ssid = false;
    s_wifi_credentials_from_scan = false;
    s_wifi_setup_page = PANEL_WIFI_SETUP_CREDENTIALS;
    render_wifi_setup();
}

static void wifi_subpage_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    if (s_password_input) lv_textarea_set_text(s_password_input, "");
    const bool back_to_results = s_wifi_setup_page == PANEL_WIFI_SETUP_CREDENTIALS &&
        s_wifi_credentials_from_scan && s_access_point_count;
    s_wifi_setup_page = back_to_results ? PANEL_WIFI_SETUP_SCAN : PANEL_WIFI_SETUP_METHODS;
    render_wifi_setup();
}

static void wifi_select_network_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_network_dropdown || s_access_point_count == 0) return;
    const uint16_t selected = lv_dropdown_get_selected(s_network_dropdown);
    if (selected >= s_access_point_count) return;
    s_wifi_selected_index = selected;
    s_wifi_credentials_from_scan = true;
    s_use_scanned_ssid = true;
    strlcpy(s_wifi_selected_ssid, s_access_points[selected].ssid,
            sizeof(s_wifi_selected_ssid));
    s_wifi_setup_page = PANEL_WIFI_SETUP_CREDENTIALS;
    render_wifi_setup();
}

static void wifi_change_network_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    s_wifi_setup_page = panel_ui_wifi_change_network_page();
    render_wifi_setup();
    scan_event(event);
}

static void device_scan_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED && s_dashboard_wifi_online &&
        s_actions.device_scan_requested != NULL) {
        s_actions.device_scan_requested(s_actions.context);
    }
}

static void create_device_login(const easyiot_discovered_device_t *device, bool from_manual);
static void create_manual_endpoint(bool restore);

static void return_to_board_list(const char *hardware_id)
{
    panel_ui_create_device_discovery(NULL);
    if (s_board_list_scroll > 0) {
        lv_obj_update_layout(s_device_list);
        lv_obj_scroll_to_y(s_device_list, s_board_list_scroll, LV_ANIM_OFF);
    }
    if (hardware_id && hardware_id[0]) {
        size_t i = panel_ui_device_index_by_id(s_devices, s_device_count, hardware_id);
        if (i < s_device_count && s_board_row_firmware[i].metadata)
            lv_obj_scroll_to_view(lv_obj_get_parent(s_board_row_firmware[i].metadata), LV_ANIM_OFF);
    }
}

static void manual_open_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    s_board_list_scroll = lv_obj_get_scroll_y(s_device_list);
    create_manual_endpoint(false);
}

static void manual_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        return_to_board_list(s_view == VIEW_BOARD_DETAIL ? s_selected_device.hardware_id : NULL);
}

static void manual_continue_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    const char *host = lv_textarea_get_text(s_host_input);
    const char *port_text = lv_textarea_get_text(s_port_input);
    uint16_t port = 0;
    if (!s_host_letter_keyboard && !panel_device_host_is_ipv4(host)) {
        lv_label_set_text(s_status_detail, "Use four numbers from 0 to 255, separated by dots.");
        return;
    }
    if (!easyiot_session_host_valid(host)) {
        lv_label_set_text(s_status_detail,
                          "Enter a valid hostname or IPv4 address");
        lv_obj_set_style_text_color(s_status_detail,
                                    panel_theme_color(COLOR_ERROR), 0);
        return;
    }
    if (!panel_ui_parse_port(port_text, &port)) {
        lv_label_set_text(s_status_detail, "Port must be between 1 and 65535");
        lv_obj_set_style_text_color(s_status_detail,
                                    panel_theme_color(COLOR_ERROR), 0);
        return;
    }

    easyiot_discovered_device_t manual = {0};
    snprintf(manual.instance, sizeof(manual.instance), "%s", host);
    snprintf(manual.hostname, sizeof(manual.hostname), "%s", host);
    manual.port = port;
    create_device_login(&manual, true);
}

static void create_board_detail(void);

static void open_board_login(const easyiot_discovered_device_t *device)
{
    create_device_login(device, false);
    if (s_actions.saved_device_login_requested &&
        s_actions.saved_device_login_requested(&s_selected_device,
                                               s_actions.context)) {
        lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
        if (s_keyboard) lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

static void device_row_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    const size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_device_count) return;
    s_board_list_scroll = lv_obj_get_scroll_y(s_device_list);
    if (s_devices_tab == PANEL_DEVICES_TAB_DASHBOARD) {
        s_selected_device = s_devices[index];
        s_selected_discovered = s_device_discovered[index];
        create_board_detail();
    } else open_board_login(&s_devices[index]);
}

static void board_choose_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        open_board_login(&s_selected_device);
}

static void close_confirmation_dialog(void)
{
    if (s_confirmation_overlay) lv_obj_del(s_confirmation_overlay);
    memset(&s_board_update_confirmation, 0, sizeof(s_board_update_confirmation));
    s_confirmation_overlay = NULL;
    s_confirming_panel_install = false;
    s_confirmation_board_id[0] = '\0';
    s_forget_network_id = 0;
}

static bool confirm_selected_board(void)
{
    const bool matches = s_view == VIEW_BOARD_DETAIL &&
        s_confirmation_board_id[0] &&
        strcmp(s_confirmation_board_id, s_selected_device.hardware_id) == 0;
    close_confirmation_dialog();
    return matches;
}

static void board_action_status(const char *text, panel_color_t color)
{
    if (s_view != VIEW_BOARD_DETAIL || !s_status_detail) return;
    lv_label_set_text(s_status_detail, text);
    lv_obj_set_style_text_color(s_status_detail, panel_theme_color(color), 0);
    lv_obj_scroll_to_view_recursive(s_status_detail, LV_ANIM_OFF);
}

static void confirmation_cancel_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    close_confirmation_dialog();
}

static void device_remove_confirm_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    if (!confirm_selected_board() || !s_actions.dashboard_selection_saved)
        return;
    const panel_ui_dashboard_save_request_t result =
        s_actions.dashboard_selection_saved(
            s_selected_device.hardware_id, NULL, 0, s_actions.context);
    const char *status = "REMOVING";
    panel_color_t color = PANEL_COLOR_INFO;
    if (result == PANEL_UI_DASHBOARD_SAVE_CAPACITY) {
        status = "DASHBOARD FULL";
        color = PANEL_COLOR_WARNING;
    } else if (result == PANEL_UI_DASHBOARD_SAVE_BUSY) {
        status = "SAVE BUSY";
        color = PANEL_COLOR_WARNING;
    } else if (result != PANEL_UI_DASHBOARD_SAVE_QUEUED) {
        status = "REMOVE FAILED";
        color = PANEL_COLOR_ERROR;
    }
    board_action_status(status, color);
}

static void device_remove_dashboard_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_confirmation_overlay)
        return;
    if (s_view != VIEW_BOARD_DETAIL || !s_selected_device.hardware_id[0]) return;

    char detail[192];
    snprintf(detail, sizeof(detail),
             "Remove all controls for %s from this dashboard? "
             "The board and its saved login stay on the panel.",
             s_selected_device.instance[0] ? s_selected_device.instance
                                         : "this board");
    s_confirmation_overlay = panel_confirm_dialog_create(
        lv_scr_act(), "Remove from dashboard?", detail, "REMOVE", PANEL_COLOR_ERROR,
        confirmation_cancel_event, device_remove_confirm_event);
    if (s_confirmation_overlay)
        strlcpy(s_confirmation_board_id, s_selected_device.hardware_id,
                sizeof(s_confirmation_board_id));
}

static void device_remove_saved_confirm_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    if (!confirm_selected_board() || !s_actions.saved_device_remove_requested ||
        s_pending_saved_device_id[0])
        return;
    const panel_ui_dashboard_save_request_t result =
        s_actions.saved_device_remove_requested(
            s_selected_device.hardware_id, s_actions.context);
    const char *status = "REMOVING SAVED";
    panel_color_t color = PANEL_COLOR_WARNING;
    if (result == PANEL_UI_DASHBOARD_SAVE_QUEUED) {
        strlcpy(s_pending_saved_device_id, s_selected_device.hardware_id,
                sizeof(s_pending_saved_device_id));
    } else if (result == PANEL_UI_DASHBOARD_SAVE_BUSY) {
        status = "SAVE BUSY";
    } else {
        status = "REMOVE FAILED";
        color = PANEL_COLOR_ERROR;
    }
    board_action_status(status, color);
}

static void device_remove_saved_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_confirmation_overlay || s_pending_saved_device_id[0])
        return;
    if (s_view != VIEW_BOARD_DETAIL || !s_selected_device.hardware_id[0]) return;
    char detail[220];
    snprintf(detail, sizeof(detail),
             "Delete %s from this panel? Its saved login, endpoint, "
             "dashboard controls, and cached session will be removed. "
             "You can add it again later.",
             s_selected_device.instance[0] ? s_selected_device.instance
                                         : "this board");
    s_confirmation_overlay = panel_confirm_dialog_create(
        lv_scr_act(), "Remove saved board?", detail, "DELETE", PANEL_COLOR_ERROR,
        confirmation_cancel_event, device_remove_saved_confirm_event);
    if (s_confirmation_overlay)
        strlcpy(s_confirmation_board_id, s_selected_device.hardware_id,
                sizeof(s_confirmation_board_id));
}

static panel_board_offer_t board_offer(const easyiot_discovered_device_t *device,
                                      bool discovered)
{
    panel_board_offer_t offer = {0};
    if (!s_dashboard_wifi_online) return offer;
    panel_session_status_t status = {0};
    const bool known = dashboard_device_session_status(device->hardware_id, &status);
    if (s_actions.board_release_requested &&
        (known ? status.role == PANEL_STATUS_HEALTHY : discovered))
        s_actions.board_release_requested(device->hardware_id, discovered ? device->firmware : NULL,
                                          &offer);
    return offer;
}

static panel_ui_board_update_state_t selected_board_update_state(void)
{
    return s_actions.board_update_status
        ? s_actions.board_update_status(s_selected_device.hardware_id) : PANEL_UI_BOARD_UPDATE_IDLE;
}

static bool board_update_enabled(const panel_board_offer_t *offer,
                                 panel_ui_board_update_state_t state)
{
    return !panel_board_batch_active() && s_actions.board_update_requested && s_actions.board_update_status &&
           s_selected_device.hardware_id[0] && !s_pending_saved_device_id[0] &&
           offer->installed[0] && offer->available[0] && state != PANEL_UI_BOARD_UPDATE_SENDING &&
           state != PANEL_UI_BOARD_UPDATE_VERIFYING && state != PANEL_UI_BOARD_UPDATE_BUSY;
}

static void refresh_board_offers(lv_timer_t *timer)
{
    (void)timer;
    if (s_board_detail.firmware) {
        const panel_ui_board_update_state_t state = selected_board_update_state();
        const panel_board_offer_t offer = board_offer(&s_selected_device, s_selected_discovered);
        panel_board_detail_update_firmware(s_board_detail.firmware, s_selected_device.firmware,
                                           s_selected_discovered, &offer);
        panel_board_detail_update_action(&s_board_detail, state, board_update_enabled(&offer, state));
        return;
    }
    for (size_t i = 0; i < s_device_count; ++i) {
        const panel_board_row_firmware_t *row = &s_board_row_firmware[i];
        if (!row->update_icon) continue;
        const easyiot_discovered_device_t *device = &s_devices[i];
        if (s_devices_tab == PANEL_DEVICES_TAB_DISCOVER) {
            const bool available = s_dashboard_wifi_online && s_device_discovered[i] &&
                device->firmware[0] && device->mcu[0] && s_actions.discovered_board_update_available &&
                s_actions.discovered_board_update_available(device->firmware, device->mcu);
            panel_board_row_show_update(row, available);
        } else {
            const panel_board_offer_t offer = board_offer(device, s_device_discovered[i]);
            panel_board_row_update_firmware(row, device, s_device_discovered[i], &offer);
        }
    }
}

static void board_update_confirm_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || !s_confirmation_overlay) return;
    const panel_board_offer_t confirmed = s_board_update_confirmation;
    if (!confirm_selected_board()) return;
    const panel_board_offer_t offer = board_offer(&s_selected_device, s_selected_discovered);
    if (!board_update_enabled(&offer, selected_board_update_state()) ||
        strcmp(confirmed.installed, offer.installed) || strcmp(confirmed.available, offer.available)) {
        board_action_status("Update offer changed. Check board info.", PANEL_COLOR_WARNING);
    } else if (!s_actions.board_update_requested(s_selected_device.hardware_id,
                                                 confirmed.installed, confirmed.available, NULL)) {
        board_action_status("Could not start the board update.", PANEL_COLOR_WARNING);
    } else {
        lv_label_set_text(s_status_detail, "");
    }
    refresh_board_offers(NULL);
}

static void board_update_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || s_view != VIEW_BOARD_DETAIL ||
        s_confirmation_overlay) return;
    const panel_board_offer_t offer = board_offer(&s_selected_device, s_selected_discovered);
    if (!board_update_enabled(&offer, selected_board_update_state())) {
        refresh_board_offers(NULL);
        return;
    }
    char detail[224];
    snprintf(detail, sizeof(detail), "%s\nInstalled %s  |  Available %s\n"
             "The board will fetch its latest firmware and restart.",
             s_selected_device.instance[0] ? s_selected_device.instance : s_selected_device.hardware_id,
             offer.installed, offer.available);
    s_confirmation_overlay = panel_confirm_dialog_create(
        lv_scr_act(), "Update board?", detail, "UPDATE", PANEL_COLOR_BRAND,
        confirmation_cancel_event, board_update_confirm_event);
    if (s_confirmation_overlay) {
        strlcpy(s_confirmation_board_id, s_selected_device.hardware_id, sizeof(s_confirmation_board_id));
        s_board_update_confirmation = offer;
    }
}

static void create_board_detail(void)
{
    const easyiot_feature_t *features[PANEL_UI_DASHBOARD_CONTROL_MAX];
    size_t count = 0;
    for (size_t i = 0; i < s_dashboard_control_count; ++i) {
        if (strcmp(s_dashboard_controls[i].hardware_id, s_selected_device.hardware_id) == 0)
            features[count++] = &s_dashboard_controls[i].feature;
    }
    lv_obj_clean(lv_scr_act());
    clear_view_handles();
    s_view = VIEW_BOARD_DETAIL;
    s_status_detail = panel_board_detail_view_create(
        &s_selected_device, s_selected_discovered, features, count, manual_back_event,
        board_choose_event, count ? device_remove_dashboard_event : NULL,
        device_remove_saved_event, board_update_event, &s_board_detail);
    refresh_board_offers(NULL);
    s_board_release_timer = lv_timer_create(refresh_board_offers, 3000, NULL);
}

static void login_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_actions.device_login_requested == NULL) return;
    const char *username = lv_textarea_get_text(s_username_input);
    const char *password = lv_textarea_get_text(s_password_input);
    if (!easyiot_session_credentials_valid(username, password)) {
        lv_label_set_text(s_status_detail,
                          "Username required when a password is entered");
        lv_obj_set_style_text_color(s_status_detail,
                                    panel_theme_color(COLOR_ERROR), 0);
        return;
    }
    if (!s_actions.device_login_requested(&s_selected_device, username,
                                          password ? password : "", s_actions.context)) {
        lv_label_set_text(s_status_detail, "Could not start login. Tap Connect to retry.");
        lv_obj_set_style_text_color(s_status_detail, panel_theme_color(COLOR_WARNING), 0);
        return;
    }
    lv_textarea_set_text(s_password_input, "");
    lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
}

static void login_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    if (s_password_input) lv_textarea_set_text(s_password_input, "");
    if (s_login_from_manual) create_manual_endpoint(true);
    else if (s_devices_tab == PANEL_DEVICES_TAB_DASHBOARD) create_board_detail();
    else return_to_board_list(s_selected_device.hardware_id);
}

static void setup_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    if ((s_view == VIEW_DEVICE_DISCOVERY && s_board_list_from_settings) ||
        (s_view == VIEW_WIFI_SETUP && s_wifi_opened_from_settings))
        panel_ui_create_settings(NULL);
    else if (dashboard_return_available())
        create_dashboard_view();
}

static void open_remote_temperature(const dashboard_control_t *control);

static void dashboard_tile_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_view != VIEW_DASHBOARD) {
        return;
    }
    const size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_dashboard_control_count) return;
    dashboard_control_t *control = &s_dashboard_controls[index];
    if (easyiot_feature_is_climate_sensor(&control->feature)) {
        open_remote_temperature(control);
        return;
    }
    if (!s_actions.device_control_requested || dashboard_command_pending() ||
        !control->feature.milestone_binary_control || !control->tile.card ||
        lv_obj_has_state(control->tile.card, LV_STATE_DISABLED))
        return;
    const int32_t requested_state =
        control->feature.numeric_state == 100 ? 0 : 100;
    // Keep the last device-confirmed state visible. The card becomes temporarily
    // non-interactive, but only a later device event may change ON/OFF.
    control->command_pending = true;
    render_dashboard_control_state(control);
    refresh_actuator_interactivity();
    s_actions.device_control_requested(control->hardware_id,
                                       control->feature.id, requested_state,
                                       s_actions.context);
}

static void arrange_move_control_to_slot(size_t control_index,
                                         size_t target_slot)
{
    if (control_index >= s_dashboard_control_count || target_slot >= 9)
        return;
    uint8_t slots[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    for (size_t index = 0; index < s_dashboard_control_count; ++index)
        slots[index] = s_dashboard_controls[index].slot;
    if (!dashboard_layout_move_slot(
            slots, s_dashboard_control_count, control_index,
            (uint8_t)(target_slot + 1)))
        return;
    for (size_t index = 0; index < s_dashboard_control_count; ++index)
        s_dashboard_controls[index].slot = slots[index];
    s_arrange_dirty = false;
    for (size_t index = 0; index < s_dashboard_control_count; ++index)
        if (slots[index] != s_arrange_original_order[index].slot) s_arrange_dirty = true;
}

static void arrange_position_cards(void)
{
    const dashboard_layout_t layout = dashboard_layout_for_count(9);
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        lv_obj_t *card = s_arrange_handles.cards[index];
        if (!card) continue;
        const size_t slot = s_dashboard_controls[index].slot - 1;
        const uint8_t column = slot % layout.columns;
        const uint8_t row = slot / layout.columns;
        lv_label_set_text_fmt(s_arrange_handles.numbers[index], "%u", (unsigned)slot + 1);
        lv_obj_set_pos(
            card,
            layout.origin_x +
                column * (layout.tile_width + layout.horizontal_gap),
            layout.origin_y +
                row * (layout.tile_height + layout.vertical_gap));
    }
}

static void arrange_position_target(size_t index)
{
    if (!s_arrange_handles.target || index >= 9) return;
    const dashboard_layout_t layout = dashboard_layout_for_count(9);
    const uint8_t column = index % layout.columns;
    const uint8_t row = index / layout.columns;
    lv_obj_set_pos(
        s_arrange_handles.target,
        layout.origin_x + column * (layout.tile_width + layout.horizontal_gap) - 2,
        layout.origin_y + row * (layout.tile_height + layout.vertical_gap) - 2);
    lv_obj_clear_flag(s_arrange_handles.target, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_arrange_handles.target);
}

static void arrange_hover(uint8_t slot)
{
    if (slot == s_arrange_hover_slot) return;
    s_arrange_hover_slot = slot;
    if (slot) {
        arrange_position_target(slot - 1);
        lv_obj_move_foreground(s_arrange_handles.cards[s_arrange_drag_index]);
        lv_label_set_text_fmt(s_arrange_handles.status, "Release at position %u", (unsigned)slot);
    } else {
        lv_obj_add_flag(s_arrange_handles.target, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_arrange_handles.status, "Release outside the grid to cancel");
    }
}

static void arrange_drag_to_point(lv_obj_t *card, const lv_point_t *point)
{
    lv_coord_t x = point->x - s_arrange_grab_offset.x;
    lv_coord_t y = point->y - s_arrange_grab_offset.y;
    if (x < 0) x = 0;
    if (x > SCREEN_WIDTH - lv_obj_get_width(card)) x = SCREEN_WIDTH - lv_obj_get_width(card);
    if (y < 54) y = 54;
    if (y > 312) y = 312;
    lv_obj_set_pos(card, x, y);
    arrange_hover(dashboard_layout_slot_at(point->x, point->y));
}

static void arrange_cancel_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || s_arrange_saving)
        return;
    if (s_arrange_original_count == s_dashboard_control_count &&
        s_arrange_original_count <= PANEL_UI_DASHBOARD_CONTROL_MAX) {
        for (size_t original = 0; original < s_arrange_original_count;
             ++original)
            for (size_t current = 0; current < s_dashboard_control_count;
                 ++current)
                if (dashboard_identity_matches(
                        s_arrange_original_order[original].hardware_id,
                        s_arrange_original_order[original].stable_id,
                        s_dashboard_controls[current].hardware_id,
                        s_dashboard_controls[current].feature.id)) {
                    s_dashboard_controls[current].slot =
                        s_arrange_original_order[original].slot;
                    break;
                }
    }
    s_arrange_dirty = false;
    create_dashboard_view();
}

static void arrange_save_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || !s_arrange_dirty ||
        s_arrange_saving || !s_actions.dashboard_order_saved)
        return;
    panel_dashboard_order_item_t order[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        strlcpy(order[index].hardware_id,
                s_dashboard_controls[index].hardware_id,
                sizeof(order[index].hardware_id));
        strlcpy(order[index].stable_id,
                s_dashboard_controls[index].feature.id,
                sizeof(order[index].stable_id));
        order[index].slot = s_dashboard_controls[index].slot;
    }
    const panel_ui_dashboard_save_request_t result =
        s_actions.dashboard_order_saved(order, s_dashboard_control_count,
                                        s_actions.context);
    memset(order, 0, sizeof(order));
    if (result != PANEL_UI_DASHBOARD_SAVE_QUEUED) {
        if (s_arrange_handles.status) {
            lv_label_set_text(
                s_arrange_handles.status,
                result == PANEL_UI_DASHBOARD_SAVE_BUSY
                    ? "Save busy - try again"
                    : "Order is invalid - dashboard unchanged");
            lv_obj_set_style_text_color(
                s_arrange_handles.status,
                panel_theme_color(PANEL_COLOR_ERROR), 0);
        }
        return;
    }
    s_arrange_saving = true;
    create_arrange_view(false);
}

static void arrange_tile_event(lv_event_t *event)
{
    if (!event || s_view != VIEW_DASHBOARD_ARRANGE || s_arrange_saving)
        return;
    const size_t index =
        (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_dashboard_control_count) return;
    lv_obj_t *card = lv_event_get_target(event);
    const lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *input = lv_indev_get_act();
    lv_point_t point = {0};
    if (input) lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED && input) {
        s_arrange_drag_index = index;
        s_arrange_grab_offset.x = point.x - lv_obj_get_x(card);
        s_arrange_grab_offset.y = point.y - lv_obj_get_y(card);
        s_arrange_hover_slot = 0;
        lv_obj_set_style_text_color(s_arrange_handles.status, panel_theme_color(PANEL_COLOR_MUTED), 0);
        lv_obj_set_style_bg_color(card, panel_theme_color(PANEL_COLOR_ON_SURFACE), 0);
        lv_obj_set_style_border_width(card, 3, 0);
        lv_obj_set_style_border_color(card, panel_theme_color(PANEL_COLOR_BRAND), 0);
        arrange_hover(s_dashboard_controls[index].slot);
        return;
    }
    if (s_arrange_drag_index != index) return;
    if (code == LV_EVENT_PRESSING && input) {
        arrange_drag_to_point(card, &point);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        const uint8_t slot = code == LV_EVENT_RELEASED && input
            ? dashboard_layout_slot_at(point.x, point.y) : 0;
        if (slot && slot != s_dashboard_controls[index].slot)
            arrange_move_control_to_slot(index, slot - 1);
        s_arrange_drag_index = SIZE_MAX;
        lv_obj_add_flag(s_arrange_handles.target, LV_OBJ_FLAG_HIDDEN);
        panel_theme_style_surface(card, false);
        arrange_position_cards();
        if (s_arrange_dirty) lv_obj_clear_state(s_arrange_handles.save, LV_STATE_DISABLED);
        else lv_obj_add_state(s_arrange_handles.save, LV_STATE_DISABLED);
        lv_label_set_text(s_arrange_handles.status, s_arrange_dirty ?
            "Review the order, then Save" : "Drag any control to a new position");
    }
}

static sensor_history_t *sensor_history_for(const dashboard_control_t *control)
{
    sensor_history_t *oldest = NULL;
    for (size_t i = 0; i < PANEL_UI_DASHBOARD_CONTROL_MAX; ++i) {
        sensor_history_t *history = &s_sensor_history[i];
        if (dashboard_identity_matches(control->hardware_id,
                                       control->feature.id,
                                       history->hardware_id,
                                       history->feature_id))
            return history;
        if (history != s_open_sensor_history &&
            (!oldest || history->activity < oldest->activity))
            oldest = history;
    }
    if (!oldest) return NULL;
    memset(oldest, 0, sizeof(*oldest));
    strlcpy(oldest->hardware_id, control->hardware_id,
            sizeof(oldest->hardware_id));
    strlcpy(oldest->feature_id, control->feature.id, sizeof(oldest->feature_id));
    oldest->activity = ++s_sensor_activity;
    return oldest;
}

static void render_sensor_graph(void)
{
    const sensor_history_t *history = s_open_sensor_history;
    lv_coord_t readings[PANEL_SENSOR_GRAPH_SAMPLES];
    const size_t first = history->count == PANEL_SENSOR_GRAPH_SAMPLES
                             ? history->next : 0;
    for (size_t i = 0; i < history->count; ++i)
        readings[i] = history->values[(first + i) % PANEL_SENSOR_GRAPH_SAMPLES];
    panel_sensor_graph_view_render(&s_sensor_graph, readings, history->count);
}

static void record_sensor_point(sensor_history_t *history, lv_coord_t value)
{
    history->values[history->next] = value;
    history->next = (history->next + 1) % PANEL_SENSOR_GRAPH_SAMPLES;
    if (history->count < PANEL_SENSOR_GRAPH_SAMPLES) ++history->count;
    history->activity = ++s_sensor_activity;
    if (history == s_open_sensor_history) render_sensor_graph();
}

static void record_temperature_gap(sensor_history_t *history)
{
    if (!history->count) return;
    const size_t last = (history->next + PANEL_SENSOR_GRAPH_SAMPLES - 1) %
                        PANEL_SENSOR_GRAPH_SAMPLES;
    if (history->values[last] != LV_CHART_POINT_NONE)
        record_sensor_point(history, LV_CHART_POINT_NONE);
}

static void mark_sensor_history_gap(const char *hardware_id)
{
    for (size_t i = 0; i < PANEL_UI_DASHBOARD_CONTROL_MAX; ++i) {
        sensor_history_t *history = &s_sensor_history[i];
        if (!history->count ||
            (hardware_id && strcmp(hardware_id, history->hardware_id) != 0))
            continue;
        record_temperature_gap(history);
    }
}

static void dashboard_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED) create_dashboard_view();
}

static void open_temperature_history(sensor_history_t *history, const char *name)
{
    if (!history || s_view != VIEW_DASHBOARD) return;
    lv_obj_clean(lv_scr_act());
    clear_view_handles();
    s_view = VIEW_SENSOR_GRAPH;
    s_open_sensor_history = history;
    panel_sensor_graph_view_create(name, dashboard_back_event, &s_sensor_graph);
    render_sensor_graph();
}

static void open_remote_temperature(const dashboard_control_t *control)
{
    open_temperature_history(sensor_history_for(control), control->feature.name);
}

static void local_temperature_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED &&
        s_environment.valid[PANEL_ENVIRONMENT_TEMPERATURE])
        open_temperature_history(&s_local_temperature_history, "Local temperature");
}

static void dashboard_long_press_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_LONG_PRESSED ||
        s_view != VIEW_DASHBOARD) return;
    const size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_dashboard_control_count) return;
    const dashboard_control_t *control = &s_dashboard_controls[index];
    if (easyiot_feature_is_climate_sensor(&control->feature))
        open_remote_temperature(control);
    else
        create_arrange_view(true);
}

static void render_device_rows(void)
{
    if (!s_device_list) return;
    memset(s_board_row_firmware, 0, sizeof(s_board_row_firmware));
    panel_devices_view_item_t items[DEVICE_LIST_MAX] = {0};
    size_t item_count = 0;
    size_t saved_count = 0;
    size_t discovered_count = 0;
    const bool discover_view = s_devices_tab == PANEL_DEVICES_TAB_DISCOVER;
    for (size_t index = 0; index < s_device_count; ++index) {
        const easyiot_discovered_device_t *device = &s_devices[index];
        panel_ui_device_summary_t summary = {0};
        if (s_actions.device_summary_requested && device->hardware_id[0])
            (void)s_actions.device_summary_requested(
                device->hardware_id, &summary, s_actions.context);
        if (summary.saved) ++saved_count;
        panel_session_status_t session_status = {0};
        const bool session_known = s_dashboard_wifi_online && dashboard_device_session_status(
            device->hardware_id, &session_status);
        const bool visible = panel_ui_device_row_visible(
            discover_view, s_device_discovered[index], summary.saved) &&
            (discover_view || panel_ui_saved_board_visible(
                summary.saved, s_device_discovered[index], session_known,
                session_status.role, s_show_offline_saved));
        if (discover_view && visible) ++discovered_count;
        if (!visible) continue;
        panel_devices_view_item_t *item = &items[item_count++];
        item->device = device;
        item->firmware_widgets = &s_board_row_firmware[index];
        item->source_index = index;
        item->discovered = s_device_discovered[index];
        item->session_known = session_known;
        item->session_status = session_status;
        if (s_pending_saved_device_id[0] &&
            strcmp(device->hardware_id, s_pending_saved_device_id) == 0) {
            item->session_known = true;
            item->session_status = (panel_session_status_t){
                "REMOVING SAVED", PANEL_STATUS_WARNING};
        }
    }
    const char *empty_text = "Check that the board is on this Wi-Fi, then tap Rescan.";
    if (!discover_view)
        empty_text = saved_count ? "No available boards" : "No saved boards";
    else if (!s_dashboard_wifi_online)
        empty_text = "Connect the panel to Wi-Fi to discover boards.";
    else if (s_discovery_state == EASYIOT_DISCOVERY_SCANNING)
        empty_text = "Nearby boards will appear here.";
    else if (s_discovery_state == EASYIOT_DISCOVERY_FAILED)
        empty_text = "Tap Rescan to try again, or enter the board address.";

    const panel_devices_view_handles_t handles = {
        .active_tab = s_devices_tab,
        .status = s_status_detail,
        .list = s_device_list,
    };
    panel_devices_view_render(&handles, items, item_count, empty_text,
                              device_row_event);
    refresh_board_offers(NULL);
    char detail[80];
    panel_color_t color = PANEL_COLOR_MUTED;
    if (discover_view && !s_dashboard_wifi_online) {
        snprintf(detail, sizeof(detail), "Wi-Fi offline");
        color = PANEL_COLOR_WARNING;
    } else if (discover_view && s_discovery_state == EASYIOT_DISCOVERY_SCANNING) {
        snprintf(detail, sizeof(detail), "Searching this network...");
        color = PANEL_COLOR_INFO;
    } else if (discover_view && s_discovery_state == EASYIOT_DISCOVERY_FAILED) {
        snprintf(detail, sizeof(detail), "Discovery failed");
        color = PANEL_COLOR_ERROR;
    } else if (discover_view) {
        snprintf(detail, sizeof(detail), "%u new board%s found",
                 (unsigned)discovered_count,
                 discovered_count == 1 ? "" : "s");
        color = discovered_count ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED;
    } else if (!s_show_offline_saved && item_count < saved_count) {
        snprintf(detail, sizeof(detail), "%u available  /  %u saved",
                 (unsigned)item_count, (unsigned)saved_count);
    } else {
        snprintf(detail, sizeof(detail), "%u saved board%s",
                 (unsigned)saved_count, saved_count == 1 ? "" : "s");
    }
    lv_label_set_text(s_status_detail, detail);
    lv_obj_set_style_text_color(s_status_detail, panel_theme_color(color), 0);
}

static void merge_saved_devices(void)
{
    static panel_saved_device_view_t saved[PANEL_DEVICE_CREDENTIAL_MAX];
    memset(saved, 0, sizeof(saved));
    if (!s_actions.saved_devices_requested) return;
    const size_t saved_count = s_actions.saved_devices_requested(
        saved, PANEL_DEVICE_CREDENTIAL_MAX, s_actions.context);
    for (size_t saved_index = 0; saved_index < saved_count; ++saved_index) {
        const panel_saved_device_view_t *candidate = &saved[saved_index];
        if (panel_ui_device_index_by_id(s_devices, s_device_count,
                                         candidate->hardware_id) != SIZE_MAX ||
            s_device_count >= DEVICE_LIST_MAX)
            continue;
        easyiot_discovered_device_t *device = &s_devices[s_device_count];
        memset(device, 0, sizeof(*device));
        snprintf(device->instance, sizeof(device->instance), "%s",
                 candidate->display_name[0] ? candidate->display_name
                                            : candidate->host);
        snprintf(device->hostname, sizeof(device->hostname), "%s",
                 candidate->host);
        snprintf(device->firmware, sizeof(device->firmware), "%s",
                 candidate->firmware);
        snprintf(device->hardware_id, sizeof(device->hardware_id), "%s",
                 candidate->hardware_id);
        device->port = candidate->port;
        s_device_discovered[s_device_count] = false;
        ++s_device_count;
    }
}

static void offline_saved_filter_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_devices_tab != PANEL_DEVICES_TAB_DASHBOARD)
        return;
    s_show_offline_saved = !s_show_offline_saved;
    panel_ui_create_device_discovery(NULL);
}

static void connect_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_actions.connect_requested == NULL) {
        return;
    }

    const char *ssid = s_use_scanned_ssid ? s_wifi_selected_ssid : lv_textarea_get_text(s_ssid_input);
    const char *password = lv_textarea_get_text(s_password_input);
    if (ssid == NULL || ssid[0] == '\0') {
        lv_label_set_text(s_status_detail, "Enter or select a network name");
        lv_obj_set_style_text_color(s_status_detail,
                                    panel_theme_color(COLOR_ERROR), 0);
        return;
    }

    if (!s_use_scanned_ssid) strlcpy(s_wifi_selected_ssid, ssid, sizeof(s_wifi_selected_ssid));
    if (!s_actions.connect_requested(ssid, password == NULL ? "" : password,
                                     s_actions.context)) {
        lv_label_set_text(s_status_detail, "Connect request could not be queued");
        lv_obj_set_style_text_color(s_status_detail,
                                    panel_theme_color(COLOR_ERROR), 0);
        return;
    }
    lv_textarea_set_text(s_password_input, "");
    s_wifi_setup_page = PANEL_WIFI_SETUP_PROGRESS;
    render_wifi_setup();
}

static void wifi_forget_confirm_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    const uint64_t network_id = s_forget_network_id;
    close_confirmation_dialog();
    if (s_dashboard_wifi_online && panel_ui_uses_network(network_id) && s_actions.forget_requested)
        s_actions.forget_requested(network_id, s_actions.context);
}

static void forget_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_actions.forget_requested || s_confirmation_overlay ||
        !s_dashboard_wifi_online || !s_current_network_id)
        return;
    s_confirmation_overlay = panel_confirm_dialog_create(
        lv_scr_act(), "Forget this network?",
        "The panel will disconnect and remove this network's saved password. "
        "It will look for another saved network.",
        "FORGET", PANEL_COLOR_ERROR, confirmation_cancel_event, wifi_forget_confirm_event);
    if (s_confirmation_overlay) s_forget_network_id = s_current_network_id;
}

static void update_status(panel_wifi_state_t state, const char *detail)
{
    const char *label = "OFFLINE";
    uint32_t color = COLOR_MUTED;

    switch (state) {
    case PANEL_WIFI_UNCONFIGURED:
        label = "SETUP";
        break;
    case PANEL_WIFI_SCANNING:
        label = "SCANNING";
        color = COLOR_INFO;
        break;
    case PANEL_WIFI_CONNECTING:
        label = "CONNECTING";
        color = COLOR_WARNING;
        break;
    case PANEL_WIFI_ONLINE:
        label = "ONLINE";
        color = COLOR_OK;
        break;
    case PANEL_WIFI_RECONNECTING:
        label = "RECONNECTING";
        color = COLOR_WARNING;
        break;
    case PANEL_WIFI_AUTH_FAILED:
        label = "AUTH FAILED";
        color = COLOR_ERROR;
        break;
    case PANEL_WIFI_FAILED:
        label = "ERROR";
        color = COLOR_ERROR;
        break;
    }

    lv_label_set_text(s_status_badge, label);
    lv_obj_set_style_text_color(s_status_badge, panel_theme_color(color), 0);
    lv_obj_set_style_border_color(s_status_badge, panel_theme_color(color), 0);
    lv_label_set_text(s_status_detail,
                      detail != NULL && detail[0] != '\0' ? detail : "—");
    lv_obj_set_style_text_color(s_status_detail, panel_theme_color(color), 0);

    if (s_view != VIEW_WIFI_SETUP) {
        return;
    }

    /*
     * A background reconnect must never trap the user.  The previous screen
     * disabled CONNECT while the saved network retried, so a changed router
     * password could not be replaced from this page.  Only an explicit
     * connection request is non-repeatable; automatic retry remains
     * interruptible by entering and submitting new credentials.
     */
    if (s_connect_button &&
        s_wifi_setup_page != PANEL_WIFI_SETUP_PROGRESS &&
        s_wifi_setup_page != PANEL_WIFI_SETUP_SCAN) {
        if (!panel_ui_wifi_connect_enabled(state))
            lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
        else
            lv_obj_clear_state(s_connect_button, LV_STATE_DISABLED);
    }

    if (s_forget_button && state == PANEL_WIFI_ONLINE && s_current_network_id) {
        lv_obj_clear_flag(s_forget_button, LV_OBJ_FLAG_HIDDEN);
    } else if (s_forget_button) {
        lv_obj_add_flag(s_forget_button, LV_OBJ_FLAG_HIDDEN);
    }

    if (s_keyboard != NULL &&
        panel_ui_wifi_keyboard_hidden(s_wifi_setup_page, state)) {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(s_ssid_input, LV_STATE_FOCUSED);
        lv_obj_clear_state(s_password_input, LV_STATE_FOCUSED);
    }
}

static void open_wifi_setup(bool from_settings, panel_wifi_setup_page_t page)
{
    s_wifi_opened_from_settings = from_settings;
    s_wifi_credentials_from_scan = false;
    s_access_point_count = 0;
    s_wifi_selected_index = 0;
    s_wifi_setup_page = page;
    s_wifi_selected_ssid[0] = '\0';
    s_use_scanned_ssid = false;
    render_wifi_setup();
}

static void ssid_edited(lv_event_t *event)
{
    (void)event;
    s_use_scanned_ssid = false;
}

static void format_ssid(const char *ssid, char display[PANEL_WIFI_SSID_MAX_LEN + 1])
{
    // One-line fields and the dropdown cannot display control characters.
    size_t i = 0;
    for (; i < PANEL_WIFI_SSID_MAX_LEN && ssid[i]; ++i) {
        const unsigned char c = (unsigned char)ssid[i];
        display[i] = c < 32 || c == 127 ? ' ' : ssid[i];
    }
    display[i] = '\0';
}

static void render_wifi_scan_choices(void)
{
    if (!panel_ui_wifi_scan_select_enabled(s_access_point_count)) {
        lv_dropdown_set_options(s_network_dropdown, "No networks found");
        if (s_connect_button)
            lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
        return;
    }

    char options[PANEL_WIFI_SCAN_RESULT_MAX * (PANEL_WIFI_SSID_MAX_LEN + 1)] = {0};
    size_t used = 0;
    for (uint8_t index = 0; index < s_access_point_count; ++index) {
        if (index) options[used++] = '\n';
        format_ssid(s_access_points[index].ssid, options + used);
        used += strlen(options + used);
    }
    lv_dropdown_set_options(s_network_dropdown, options);
    lv_dropdown_set_selected(s_network_dropdown, s_wifi_selected_index);
    if (s_connect_button)
        lv_obj_clear_state(s_connect_button, LV_STATE_DISABLED);
}

static void render_wifi_setup(void)
{
    panel_wifi_setup_handles_t handles = {0};
    char display_ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
    format_ssid(s_wifi_selected_ssid, display_ssid);

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_WIFI_SETUP;
    if (s_wifi_setup_page == PANEL_WIFI_SETUP_SCAN) {
        panel_wifi_setup_view_create_scan(
            wifi_subpage_back_event, scan_event, wifi_select_network_event,
            dropdown_event, &handles);
    } else if (s_wifi_setup_page == PANEL_WIFI_SETUP_CREDENTIALS) {
        panel_wifi_setup_view_create_credentials(
            display_ssid, wifi_subpage_back_event, connect_event,
            input_event, keyboard_event, &handles);
    } else if (s_wifi_setup_page == PANEL_WIFI_SETUP_PROGRESS) {
        panel_wifi_setup_view_create_progress(
            display_ssid, wifi_change_network_event, &handles);
    } else {
        panel_wifi_setup_view_create_methods(
            s_wifi_opened_from_settings || dashboard_return_available(), s_wifi_portal_active,
            s_wifi_portal_ssid, s_wifi_portal_code, setup_back_event,
            wifi_method_scan_event, wifi_method_manual_event, forget_event,
            &handles);
    }
    s_status_badge = handles.status_badge;
    s_status_detail = handles.status;
    s_network_dropdown = handles.network_dropdown;
    s_ssid_input = handles.ssid;
    if (s_ssid_input) lv_obj_add_event_cb(s_ssid_input, ssid_edited, LV_EVENT_VALUE_CHANGED, NULL);
    s_password_input = handles.password;
    s_connect_button = handles.connect;
    s_forget_button = handles.forget;
    s_keyboard = handles.keyboard;
    if (s_wifi_setup_page == PANEL_WIFI_SETUP_SCAN && s_access_point_count) {
        render_wifi_scan_choices();
        update_status(s_wifi_state, "Choose a network from the list");
    }
    if (s_wifi_setup_page == PANEL_WIFI_SETUP_METHODS) {
        const char *detail = s_wifi_status_detail;
        if (!detail[0]) detail = s_wifi_state == PANEL_WIFI_ONLINE
            ? "Connected to Wi-Fi" : "Choose a network to connect";
        update_status(s_wifi_state, detail);
    }
}

static panel_board_check_t lookup_saved_board(const char *id, panel_board_check_offer_t *offer,
                                              bool first_check)
{
    if (!s_dashboard_wifi_online) return PANEL_BOARD_CHECK_OFFLINE;
    panel_session_status_t status = {0};
    const bool known = dashboard_device_session_status(id, &status);
    if (known && status.role != PANEL_STATUS_HEALTHY) return PANEL_BOARD_CHECK_OFFLINE;
    size_t index = panel_ui_device_index_by_id(s_devices, s_device_count, id);
    bool discovered = index < s_device_count && s_device_discovered[index];
    if (!known && s_discovery_state == EASYIOT_DISCOVERY_SCANNING) return PANEL_BOARD_CHECK_DISCOVERING;
    if (!known && !discovered) return PANEL_BOARD_CHECK_OFFLINE;
    panel_board_check_t result = s_actions.check_board_release(id, offer);
    if (result != PANEL_BOARD_CHECK_OFFLINE || !discovered) return result;
    // Saved boards without Home controls may have no session after a reboot.
    if (first_check && (!s_actions.prepare_saved_board_check ||
        !s_actions.prepare_saved_board_check(&s_devices[index]))) return PANEL_BOARD_CHECK_UNAVAILABLE;
    return PANEL_BOARD_CHECK_PENDING;
}

static void start_board_check(void)
{
    if (s_actions.refresh_board_releases(s_dashboard_wifi_online))
        s_discovery_state = EASYIOT_DISCOVERY_SCANNING;
}

static void check_boards_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    lv_obj_clean(lv_scr_act());
    clear_view_handles();
    s_view = VIEW_BOARD_UPDATES;
    panel_board_batch_open(&s_actions, lookup_saved_board, start_board_check, navigation_my_boards_event);
}

void panel_ui_create_device_discovery(const panel_ui_actions_t *actions)
{
    if (actions != NULL) {
        s_actions = *actions;
    }

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DEVICE_DISCOVERY;
    panel_devices_view_handles_t handles = {0};
    panel_devices_view_create(
        dashboard_return_available() || s_board_list_from_settings, s_dashboard_wifi_online, s_devices_tab,
        s_show_offline_saved, setup_back_event, navigation_my_boards_event,
        navigation_add_board_event, manual_open_event, device_scan_event,
        offline_saved_filter_event, check_boards_event, &handles);
    s_status_badge = handles.header_status;
    s_status_detail = handles.status;
    s_device_list = handles.list;
    s_device_rescan = handles.rescan;
    merge_saved_devices();
    render_device_rows();
    s_board_release_timer = lv_timer_create(refresh_board_offers, 3000, NULL);
}

static void create_manual_endpoint(bool restore)
{
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_MANUAL_ENDPOINT;
    if (!restore) s_host_letter_keyboard = false;
    panel_device_setup_handles_t handles = {0};
    panel_device_setup_view_create_manual(
        manual_back_event, manual_continue_event, input_event, keyboard_event,
        manual_address_mode_event, &handles);
    s_status_badge = handles.status_badge;
    s_host_input = handles.host;
    s_address_mode_label = handles.mode_label;
    s_port_input = handles.port;
    s_status_detail = handles.status;
    s_connect_button = handles.connect;
    s_keyboard = handles.keyboard;
    if (restore) {
        char port[6];
        snprintf(port, sizeof(port), "%u", (unsigned)s_selected_device.port);
        lv_textarea_set_text(s_host_input, s_selected_device.hostname);
        lv_textarea_set_text(s_port_input, port);
        if (s_host_letter_keyboard) lv_label_set_text(s_address_mode_label, "Use numbers");
    }
    show_input_keyboard(s_host_input);
}

static void create_device_login(const easyiot_discovered_device_t *device, bool from_manual)
{
    if (!device) return;
    s_login_from_manual = from_manual;
    s_selected_device = *device;
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DEVICE_LOGIN;
    panel_device_setup_handles_t handles = {0};
    panel_device_setup_view_create_login(
        device, login_back_event, login_event, input_event, keyboard_event,
        &handles);
    s_username_input = handles.username;
    s_password_input = handles.password;
    s_status_badge = handles.status_badge;
    s_status_detail = handles.status;
    s_connect_button = handles.connect;
    s_keyboard = handles.keyboard;
}

static void create_dashboard_view(void);

static size_t feature_selected_count(void)
{
    size_t count = 0;
    for (size_t index = 0; index < s_feature_option_count; ++index)
        if (s_feature_selected[index]) ++count;
    return count;
}

static void update_feature_capacity_status(bool capacity_reached)
{
    if (!s_feature_view.status) return;
    char status[80];
    if (s_feature_selection_limit == 0)
        snprintf(status, sizeof(status), "Home is full. Free a slot on another board.");
    else if (capacity_reached)
        snprintf(status, sizeof(status), "At the limit. Clear one choice to select another.");
    else {
        const size_t selected = feature_selected_count();
        const size_t free_slots = selected < s_feature_selection_limit ? s_feature_selection_limit - selected : 0;
        snprintf(status, sizeof(status), "%u selected  |  %u Home slot%s free",
                 (unsigned)selected, (unsigned)free_slots, free_slots == 1 ? "" : "s");
    }
    lv_label_set_text(s_feature_view.status, status);
    lv_obj_set_style_text_color(
        s_feature_view.status,
        panel_theme_color(capacity_reached ? COLOR_WARNING : COLOR_MUTED), 0);
}

static void feature_checkbox_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED) return;
    lv_obj_t *check = lv_event_get_target(event);
    size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_feature_option_count || check != s_feature_view.checks[index]) return;
    s_feature_selected[index] = lv_obj_has_state(check, LV_STATE_CHECKED);
    if (s_feature_selected[index] && feature_selected_count() > s_feature_selection_limit) {
        s_feature_selected[index] = false;
        lv_obj_clear_state(check, LV_STATE_CHECKED);
        update_feature_capacity_status(true);
        return;
    }
    update_feature_capacity_status(false);
}

static void set_feature_selection_enabled(bool enabled)
{
    const lv_state_t state = LV_STATE_DISABLED;
    for (size_t index = 0; index < s_feature_option_count; ++index) {
        if (!s_feature_view.checks[index]) continue;
        if (enabled)
            lv_obj_clear_state(s_feature_view.checks[index], state);
        else
            lv_obj_add_state(s_feature_view.checks[index], state);
    }
    lv_obj_t *buttons[] = {
        s_feature_view.select_all,
        s_feature_view.clear_all,
        s_feature_view.apply,
        s_feature_view.range,
    };
    for (size_t index = 0; index < sizeof(buttons) / sizeof(buttons[0]);
         ++index) {
        if (!buttons[index]) continue;
        if (enabled)
            lv_obj_clear_state(buttons[index], state);
        else
            lv_obj_add_state(buttons[index], state);
    }
    if (enabled && s_feature_view.select_all &&
        (!s_feature_option_count || !s_feature_selection_limit))
        lv_obj_add_state(s_feature_view.select_all, state);
    if (enabled && !s_feature_option_count && s_feature_view.clear_all)
        lv_obj_add_state(s_feature_view.clear_all, state);
}

static void feature_select_all_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    panel_ui_select_all(s_feature_selected, s_feature_option_count, s_feature_selection_limit);
    for (size_t index = 0; index < s_feature_option_count; ++index) {
        if (!s_feature_view.checks[index]) continue;
        if (s_feature_selected[index])
            lv_obj_add_state(s_feature_view.checks[index], LV_STATE_CHECKED);
        else
            lv_obj_clear_state(s_feature_view.checks[index], LV_STATE_CHECKED);
    }
    update_feature_capacity_status(false);
}

static void feature_clear_all_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    memset(s_feature_selected, 0, sizeof(s_feature_selected));
    for (size_t index = 0; index < s_feature_option_count; ++index)
        if (s_feature_view.checks[index])
            lv_obj_clear_state(s_feature_view.checks[index], LV_STATE_CHECKED);
    update_feature_capacity_status(false);
}

static void feature_apply_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        lv_obj_has_state(lv_event_get_target(event), LV_STATE_DISABLED)) return;
    easyiot_feature_t selected[PANEL_UI_DASHBOARD_CONTROL_MAX];
    size_t count = 0;
    for (size_t index = 0; index < s_feature_option_count; ++index) {
        if (s_feature_selected[index] &&
            count < PANEL_UI_DASHBOARD_CONTROL_MAX)
            selected[count++] = s_feature_options[index];
    }
    const panel_ui_dashboard_save_request_t result =
        s_actions.dashboard_selection_saved
            ? s_actions.dashboard_selection_saved(
                  s_feature_device_id, selected, count, s_actions.context)
            : PANEL_UI_DASHBOARD_SAVE_INVALID;
    if (result != PANEL_UI_DASHBOARD_SAVE_QUEUED) {
        if (s_feature_view.status) {
            const char *detail = "Invalid dashboard selection";
            if (result == PANEL_UI_DASHBOARD_SAVE_CAPACITY)
                detail = "Dashboard full - remove another control";
            else if (result == PANEL_UI_DASHBOARD_SAVE_BUSY)
                detail = "Save busy - try again";
            lv_label_set_text(s_feature_view.status, detail);
            lv_obj_set_style_text_color(s_feature_view.status,
                                        panel_theme_color(COLOR_ERROR), 0);
        }
        return;
    }
    if (s_feature_view.status) {
        lv_label_set_text(s_feature_view.status, "Saving dashboard...");
        lv_obj_set_style_text_color(s_feature_view.status,
                                    panel_theme_color(COLOR_INFO), 0);
    }
    set_feature_selection_enabled(false);
}

static void feature_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || !s_feature_view.apply ||
        lv_obj_has_state(s_feature_view.apply, LV_STATE_DISABLED)) return;
    panel_ui_device_summary_t summary = {0};
    if (s_feature_device_id[0] && s_actions.device_summary_requested &&
        s_actions.device_session_release_requested &&
        s_actions.device_summary_requested(s_feature_device_id, &summary,
                                           s_actions.context) &&
        summary.dashboard_control_count == 0)
        s_actions.device_session_release_requested(s_feature_device_id,
                                                   s_actions.context);
    if (s_devices_tab == PANEL_DEVICES_TAB_DASHBOARD) create_board_detail();
    else return_to_board_list(s_feature_device_id);
}

static void feature_range_event(lv_event_t *event)
{
    if (s_view == VIEW_DEVICE_FEATURES && lv_event_get_code(event) == LV_EVENT_VALUE_CHANGED)
        panel_feature_selector_render_range(&s_feature_view, s_feature_options, s_feature_option_count,
                                           s_feature_selected, feature_checkbox_event);
}

void panel_ui_show_device_features(const char *hardware_id,
                                   const char *device_name,
                                   const easyiot_feature_t *features,
                                   size_t feature_count,
                                   bool selection_configured,
                                   size_t selection_limit)
{
    if (!hardware_id || !hardware_id[0] || !features ||
        s_view != VIEW_DEVICE_LOGIN ||
        !panel_ui_login_event_matches(s_selected_device.hardware_id,
                                      hardware_id,
                                      EASYIOT_SESSION_CONFIG_READY, false))
        return;
    s_feature_configured = selection_configured;
    strlcpy(s_feature_device_id, hardware_id, sizeof(s_feature_device_id));
    s_feature_option_count = dashboard_collect_supported_features(
        features, feature_count, s_feature_options, EASYIOT_FEATURE_MAX);
    s_feature_selection_limit =
        selection_limit < PANEL_UI_DASHBOARD_CONTROL_MAX
            ? selection_limit
            : PANEL_UI_DASHBOARD_CONTROL_MAX;

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DEVICE_FEATURES;
    for (size_t index = 0; index < s_feature_option_count; ++index) {
        bool already_selected = false;
        for (size_t existing = 0; existing < s_dashboard_control_count;
             ++existing) {
            if (strcmp(s_dashboard_controls[existing].hardware_id,
                       hardware_id) == 0 &&
                strcmp(s_dashboard_controls[existing].feature.id,
                       s_feature_options[index].id) == 0) {
                already_selected = true;
                break;
            }
        }
        // New boards are explicit opt-in. Authentication must not silently
        // select every feature and fill the dashboard.
        s_feature_initial[index] = already_selected;
    }
    memcpy(s_feature_selected, s_feature_initial, s_feature_option_count * sizeof(s_feature_selected[0]));
    panel_feature_selector_view_create(
        device_name, s_feature_options, s_feature_option_count,
        s_feature_selection_limit, s_feature_selected, feature_back_event,
        feature_checkbox_event, feature_select_all_event,
        feature_clear_all_event, feature_apply_event, feature_range_event, &s_feature_view);
    update_feature_capacity_status(false);
}

void panel_ui_apply_dashboard_save_result(
    const char *hardware_id, const easyiot_feature_t *features,
    size_t feature_count, bool saved, const char *detail)
{
    if (!hardware_id || !hardware_id[0]) return;
    if (saved) {
        const bool selected_from_feature_list = s_view == VIEW_DEVICE_FEATURES &&
            strcmp(s_feature_device_id, hardware_id) == 0;
        const bool cleared_from_detail = s_view == VIEW_BOARD_DETAIL &&
            strcmp(s_selected_device.hardware_id, hardware_id) == 0;
        merge_dashboard(hardware_id, features, feature_count, false);
        if (!selected_from_feature_list && !cleared_from_detail) {
            if (s_view == VIEW_DEVICE_DISCOVERY) render_device_rows();
            return;
        }
        if (selected_from_feature_list && s_devices_tab != PANEL_DEVICES_TAB_DASHBOARD) {
            s_board_list_scroll = 0;
            s_devices_tab = PANEL_DEVICES_TAB_DASHBOARD;
        }
        // Saving controls is not an explicit request to open the dashboard.
        // Return to board management so another board can be added.
        return_to_board_list(hardware_id);
        return;
    }
    if (s_view == VIEW_BOARD_DETAIL && strcmp(hardware_id, s_selected_device.hardware_id) == 0)
        board_action_status(detail && detail[0] ? detail : "Remove failed", PANEL_COLOR_ERROR);
    if (s_view == VIEW_DEVICE_FEATURES &&
        strcmp(s_feature_device_id, hardware_id) == 0 && s_feature_view.status) {
        lv_label_set_text(s_feature_view.status,
                          detail && detail[0] ? detail
                                              : "Dashboard save failed");
        lv_obj_set_style_text_color(s_feature_view.status,
                                    panel_theme_color(COLOR_ERROR), 0);
        set_feature_selection_enabled(true);
    }
}

void panel_ui_apply_saved_device_remove_result(
    const char *hardware_id, bool removed, const char *detail)
{
    if (!hardware_id || !hardware_id[0] ||
        strcmp(s_pending_saved_device_id, hardware_id) != 0)
        return;
    memset(s_pending_saved_device_id, 0,
           sizeof(s_pending_saved_device_id));
    if (removed) {
        merge_dashboard(hardware_id, NULL, 0, false);
        if (s_view == VIEW_BOARD_DETAIL && !strcmp(hardware_id, s_selected_device.hardware_id)) {
            s_devices_tab = PANEL_DEVICES_TAB_DASHBOARD;
            return_to_board_list(NULL);
        } else if (s_view == VIEW_DEVICE_DISCOVERY) {
            panel_ui_create_device_discovery(NULL);
        }
        return;
    }
    if (s_view == VIEW_BOARD_DETAIL && strcmp(hardware_id, s_selected_device.hardware_id) == 0) {
        board_action_status(detail && detail[0] ? detail : "Board removal failed", PANEL_COLOR_ERROR);
    } else if (s_view == VIEW_DEVICE_DISCOVERY && s_status_detail) {
        lv_label_set_text(s_status_detail, detail && detail[0] ? detail : "Board removal failed");
        lv_obj_set_style_text_color(s_status_detail,
                                    panel_theme_color(PANEL_COLOR_ERROR), 0);
    }
}

void panel_ui_apply_dashboard_order_save_result(bool saved,
                                                const char *detail)
{
    if (s_view != VIEW_DASHBOARD_ARRANGE || !s_arrange_saving) return;
    s_arrange_saving = false;
    if (saved) {
        s_arrange_dirty = false;
        create_dashboard_view();
        return;
    }
    if (s_arrange_handles.status) {
        lv_label_set_text(s_arrange_handles.status,
                          detail && detail[0] ? detail
                                              : "Order save failed");
        lv_obj_set_style_text_color(s_arrange_handles.status,
                                    panel_theme_color(PANEL_COLOR_ERROR), 0);
    }
    if (s_arrange_handles.save)
        lv_obj_clear_state(s_arrange_handles.save, LV_STATE_DISABLED);
    if (s_arrange_handles.cancel)
        lv_obj_clear_state(s_arrange_handles.cancel, LV_STATE_DISABLED);
}

static void settings_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || s_appearance_pending)
        return;
    if (dashboard_return_available())
        create_dashboard_view();
    else {
        s_board_list_from_settings = false;
        panel_ui_create_device_discovery(NULL);
    }
}

static void settings_devices_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED && !s_appearance_pending) {
        s_board_list_from_settings = true;
        s_devices_tab = dashboard_has_saved_controls()
                            ? PANEL_DEVICES_TAB_DASHBOARD
                            : PANEL_DEVICES_TAB_DISCOVER;
        panel_ui_create_device_discovery(NULL);
    }
}

static void settings_wifi_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED && !s_appearance_pending)
        open_wifi_setup(true, PANEL_WIFI_SETUP_METHODS);
}

static void settings_appearance_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_actions.color_scheme_requested || s_appearance_pending)
        return;
    const panel_color_scheme_t requested =
        s_color_scheme == PANEL_COLOR_SCHEME_DARK
            ? PANEL_COLOR_SCHEME_LIGHT
            : PANEL_COLOR_SCHEME_DARK;
    if (!s_actions.color_scheme_requested(requested, s_actions.context)) {
        if (s_appearance_detail) {
            lv_label_set_text(s_appearance_detail,
                              "Could not queue theme save");
            lv_obj_set_style_text_color(
                s_appearance_detail, panel_theme_color(COLOR_ERROR), 0);
        }
        return;
    }
    s_appearance_pending = true;
    if (s_appearance_detail) {
        lv_label_set_text(s_appearance_detail,
                          requested == PANEL_COLOR_SCHEME_LIGHT
                              ? "Saving light theme..."
                              : "Saving dark theme...");
        lv_obj_set_style_text_color(
            s_appearance_detail, panel_theme_color(COLOR_WARNING), 0);
    }
}

static void dashboard_appearance_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_actions.color_scheme_requested || s_appearance_pending)
        return;
    const panel_color_scheme_t requested =
        s_color_scheme == PANEL_COLOR_SCHEME_DARK
            ? PANEL_COLOR_SCHEME_LIGHT
            : PANEL_COLOR_SCHEME_DARK;
    if (!s_actions.color_scheme_requested(requested, s_actions.context)) {
        if (s_session_badge) {
            lv_obj_clear_flag(s_session_badge, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_session_badge, "SAVE ERR");
            panel_theme_style_badge(s_session_badge, PANEL_COLOR_ERROR);
        }
        return;
    }
    s_appearance_pending = true;
    if (s_theme_button)
        lv_obj_add_state(s_theme_button, LV_STATE_DISABLED);
}

static void time_settings_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED && !s_timezone_pending)
        panel_ui_create_settings(NULL);
}

static void display_settings_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED &&
        !s_display_settings_pending)
        panel_ui_create_settings(NULL);
}

static void display_settings_save_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_actions.display_settings_requested || s_display_settings_pending ||
        !s_display_handles.timeout || !s_display_handles.menu_timeout)
        return;
    const panel_display_settings_t requested = {
        .screen = (panel_display_timeout_t)lv_dropdown_get_selected(s_display_handles.timeout),
        .menu = (panel_menu_timeout_t)lv_dropdown_get_selected(s_display_handles.menu_timeout),
    };
    if (!panel_display_settings_valid(requested) ||
        !s_actions.display_settings_requested(requested, s_actions.context)) {
        if (s_display_handles.status) {
            lv_label_set_text(s_display_handles.status,
                              "Could not queue display settings");
            lv_obj_set_style_text_color(
                s_display_handles.status,
                panel_theme_color(PANEL_COLOR_ERROR), 0);
        }
        return;
    }
    s_display_settings_pending = true;
    if (s_display_handles.save)
        lv_obj_add_state(s_display_handles.save, LV_STATE_DISABLED);
    if (s_display_handles.status) {
        lv_label_set_text(s_display_handles.status,
                          "Saving display settings...");
        lv_obj_set_style_text_color(
            s_display_handles.status,
            panel_theme_color(PANEL_COLOR_WARNING), 0);
    }
}

static void settings_display_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_appearance_pending || s_display_settings_pending)
        return;
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DISPLAY_SETTINGS;
    panel_display_settings_view_create(
        s_display_settings, display_settings_back_event,
        display_settings_save_event, &s_display_handles);
}

static void time_settings_save_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_actions.timezone_requested || s_timezone_pending ||
        !s_time_handles.timezone)
        return;
    const panel_timezone_t requested = (panel_timezone_t)
        lv_dropdown_get_selected(s_time_handles.timezone);
    if (!panel_timezone_valid(requested) ||
        !s_actions.timezone_requested(requested, s_actions.context)) {
        if (s_time_handles.status) {
            lv_label_set_text(s_time_handles.status,
                              "Could not queue time-zone save");
            lv_obj_set_style_text_color(
                s_time_handles.status, panel_theme_color(PANEL_COLOR_ERROR), 0);
        }
        return;
    }
    s_timezone_pending = true;
    if (s_time_handles.save)
        lv_obj_add_state(s_time_handles.save, LV_STATE_DISABLED);
    if (s_time_handles.status) {
        lv_label_set_text(s_time_handles.status, "Saving time zone...");
        lv_obj_set_style_text_color(
            s_time_handles.status, panel_theme_color(PANEL_COLOR_WARNING), 0);
    }
}

static void settings_time_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_appearance_pending || s_timezone_pending)
        return;
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_TIME_SETTINGS;
    panel_time_settings_view_create(
        s_timezone, time_settings_back_event, time_settings_save_event,
        &s_time_handles);
}

static void diagnostics_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        panel_ui_create_settings(NULL);
}

static void request_diagnostics(lv_timer_t *timer)
{
    (void)timer;
    if (s_actions.diagnostics_requested) s_actions.diagnostics_requested(s_actions.context);
}

void panel_ui_apply_diagnostics(const panel_ui_diagnostics_t *snapshot)
{
    if (snapshot && s_view == VIEW_DIAGNOSTICS)
        panel_diagnostics_view_refresh(&s_diagnostics, snapshot);
}

static void settings_diagnostics_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || s_appearance_pending)
        return;
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DIAGNOSTICS;
    panel_diagnostics_view_create(&s_diagnostics, diagnostics_back_event);
    request_diagnostics(NULL);
    s_diagnostics_timer = lv_timer_create(request_diagnostics, 3000, NULL);
}

static void render_dashboard_firmware(void)
{
    if (!s_firmware_label) return;
    const char *version = esp_app_get_description()->version;
    const int milestone_length = (int)strcspn(version, "+");
    const bool available = s_update_result.state == PANEL_UPDATE_NEWER ||
                           s_update_result.state == PANEL_UPDATE_INSTALL_FAILED;
    char text[PANEL_UPDATE_VERSION_SIZE + sizeof("FW. " LV_SYMBOL_DOWNLOAD " ")];
    snprintf(text, sizeof(text), "FW. %.*s%s", milestone_length, version,
             available && s_update_result.asset_url[0] ? " " LV_SYMBOL_DOWNLOAD : "");
    lv_label_set_text(s_firmware_label, text);
    lv_obj_set_style_text_color(s_firmware_label, panel_theme_color(
        available ? PANEL_COLOR_BRAND : COLOR_MUTED), 0);
}

void panel_ui_apply_update_result(const panel_update_result_t *result)
{
    if (!result) return;
    if (s_confirming_panel_install &&
        ((result->state != PANEL_UPDATE_NEWER && result->state != PANEL_UPDATE_INSTALL_FAILED) ||
         result->preview != s_update_result.preview ||
         strcmp(result->version, s_update_result.version) ||
         strcmp(result->asset_url, s_update_result.asset_url)))
        close_confirmation_dialog();
    s_update_result = *result;
    if (s_release_check_timer && result->state != PANEL_UPDATE_CHECKING) {
        s_last_update_result_tick = lv_tick_get();
        uint32_t delay = RELEASE_REFRESH_MS;
        if (result->state == PANEL_UPDATE_CLOCK_UNSET)
            delay = RELEASE_INITIAL_DELAY_MS;
        else if (result->state == PANEL_UPDATE_UNAVAILABLE ||
                 result->state == PANEL_UPDATE_INVALID_RELEASE)
            delay = RELEASE_RETRY_MS;
        lv_timer_set_period(s_release_check_timer, delay);
        lv_timer_reset(s_release_check_timer);
    }
    if (s_view == VIEW_UPDATES)
        panel_updates_view_render(&s_updates_handles, &s_update_result,
                                  s_dashboard_wifi_online);
    else if (s_view == VIEW_DASHBOARD)
        render_dashboard_firmware();
}

static void check_for_release(lv_timer_t *timer)
{
    if (!s_dashboard_wifi_online) {
        lv_timer_set_period(timer, RELEASE_INITIAL_DELAY_MS);
        return;
    }
    if (s_update_result.state == PANEL_UPDATE_CHECKING ||
        s_update_result.state == PANEL_UPDATE_DOWNLOADING ||
        s_update_result.state == PANEL_UPDATE_VERIFYING ||
        s_update_result.state == PANEL_UPDATE_RESTARTING || s_confirmation_overlay) return;
    const bool started = s_actions.release_check_requested &&
                         s_actions.release_check_requested(s_actions.context);
    const panel_update_result_t result = {
        .state = started ? PANEL_UPDATE_CHECKING : PANEL_UPDATE_UNAVAILABLE,
    };
    panel_ui_apply_update_result(&result);
}

static bool install_available(void)
{
    return s_dashboard_wifi_online && s_update_result.asset_url[0] &&
           (s_update_result.state == PANEL_UPDATE_NEWER ||
            s_update_result.state == PANEL_UPDATE_INSTALL_FAILED);
}

static void confirm_install_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED || !s_confirming_panel_install) return;
    close_confirmation_dialog();
    if (!install_available() || !s_actions.install_release) return;
    s_update_result.percent = 0;
    s_update_result.state = s_actions.install_release(&s_update_result)
        ? PANEL_UPDATE_DOWNLOADING : PANEL_UPDATE_INSTALL_FAILED;
    panel_ui_apply_update_result(&s_update_result);
}

static void offer_install_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_confirmation_overlay || !install_available()) return;
    char detail[144];
    snprintf(detail, sizeof(detail), "Install %s%s? The panel will restart. Keep it powered on.",
             s_update_result.preview ? "test version " : "version ", s_update_result.version);
    s_confirmation_overlay = panel_confirm_dialog_create(
        lv_scr_act(), "Update panel?", detail, "UPDATE", PANEL_COLOR_ERROR,
        confirmation_cancel_event, confirm_install_event);
    s_confirming_panel_install = s_confirmation_overlay != NULL;
}

static void create_updates_view(lv_event_cb_t back)
{
    lv_obj_clean(lv_scr_act());
    clear_view_handles();
    s_view = VIEW_UPDATES;
    panel_updates_view_create(esp_app_get_description()->version, back,
                              offer_install_event, &s_updates_handles);
    if (s_release_check_timer &&
        (s_update_result.state == PANEL_UPDATE_IDLE ||
         lv_tick_elaps(s_last_update_result_tick) >= 60000))
        lv_timer_ready(s_release_check_timer);
    panel_updates_view_render(&s_updates_handles, &s_update_result,
                              s_dashboard_wifi_online);
}

static void settings_updates_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED && !s_appearance_pending)
        create_updates_view(diagnostics_back_event);
}

static void dashboard_updates_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        create_updates_view(dashboard_back_event);
}

static void navigation_close_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_navigation_overlay)
        return;
    if (s_dashboard_redraw_due) {
        create_dashboard_view();
        return;
    }
    lv_obj_del(s_navigation_overlay);
    s_navigation_overlay = NULL;
}

static void navigation_dashboard_event(lv_event_t *event)
{
    navigation_close_event(event);
}

static void navigation_arrange_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_dashboard_control_count == 0)
        return;
    create_arrange_view(true);
}

static void navigation_add_board_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    s_devices_tab = PANEL_DEVICES_TAB_DISCOVER;
    panel_ui_create_device_discovery(NULL);
    if (s_dashboard_wifi_online && s_actions.device_scan_requested)
        s_actions.device_scan_requested(s_actions.context);
}

static void navigation_my_boards_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    s_devices_tab = PANEL_DEVICES_TAB_DASHBOARD;
    panel_ui_create_device_discovery(NULL);
}

static void navigation_settings_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        panel_ui_create_settings(NULL);
}

static void navigation_menu_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_navigation_overlay)
        return;
    const panel_navigation_callbacks_t callbacks = {
        .close = navigation_close_event,
        .dashboard = navigation_dashboard_event,
        .arrange_controls = s_dashboard_control_count > 0
                                ? navigation_arrange_event : NULL,
        .add_board = navigation_add_board_event,
        .my_boards = navigation_my_boards_event,
        .settings = navigation_settings_event,
    };
    s_menu_entered_at = lv_tick_get();
    s_navigation_overlay =
        panel_navigation_view_create(lv_scr_act(), &callbacks);
}

void panel_ui_create_settings(const panel_ui_actions_t *actions)
{
    if (actions) s_actions = *actions;

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_SETTINGS;
    s_status_badge = panel_settings_view_create(
        s_dashboard_wifi_online, s_color_scheme, s_timezone,
        settings_back_event,
        settings_devices_event, settings_wifi_event,
        settings_appearance_event, &s_appearance_detail,
        s_display_settings, settings_display_event,
        settings_time_event, settings_updates_event,
        settings_diagnostics_event);
}

void panel_ui_apply_display_settings_result(panel_display_settings_t settings,
                                           bool saved, const char *detail)
{
    s_display_settings_pending = false;
    if (!panel_display_settings_valid(settings)) return;
    if (!saved) {
        if (s_view == VIEW_DISPLAY_SETTINGS && s_display_handles.status) {
            if (s_display_handles.save)
                lv_obj_clear_state(s_display_handles.save, LV_STATE_DISABLED);
            lv_label_set_text(s_display_handles.status,
                              detail && detail[0] ? detail
                                                  : "Display save failed");
            lv_obj_set_style_text_color(
                s_display_handles.status,
                panel_theme_color(PANEL_COLOR_ERROR), 0);
        }
        return;
    }
    panel_ui_set_display_settings(settings);
    if (s_view == VIEW_DISPLAY_SETTINGS) panel_ui_create_settings(NULL);
}

void panel_ui_apply_color_scheme_result(panel_color_scheme_t scheme,
                                        bool saved, const char *detail)
{
    s_appearance_pending = false;
    if (!panel_color_scheme_valid(scheme)) return;
    if (!saved) {
        if (s_view == VIEW_SETTINGS && s_appearance_detail) {
            lv_label_set_text(s_appearance_detail,
                              detail && detail[0] ? detail
                                                  : "Theme save failed");
            lv_obj_set_style_text_color(
                s_appearance_detail, panel_theme_color(COLOR_ERROR), 0);
        }
        if (s_view == VIEW_DASHBOARD) {
            if (s_theme_button)
                lv_obj_clear_state(s_theme_button, LV_STATE_DISABLED);
            if (s_session_badge) {
                lv_obj_clear_flag(s_session_badge, LV_OBJ_FLAG_HIDDEN);
                lv_label_set_text(s_session_badge, "SAVE ERR");
                panel_theme_style_badge(s_session_badge, PANEL_COLOR_ERROR);
            }
        }
        return;
    }
    panel_ui_set_color_scheme(scheme);
    if (s_view == VIEW_SETTINGS) panel_ui_create_settings(NULL);
    else if (s_view == VIEW_DASHBOARD) create_dashboard_view();
}

void panel_ui_apply_timezone_result(panel_timezone_t timezone,
                                    bool saved, const char *detail)
{
    s_timezone_pending = false;
    if (!panel_timezone_valid(timezone)) return;
    if (!saved) {
        if (s_view == VIEW_TIME_SETTINGS && s_time_handles.status) {
            if (s_time_handles.save)
                lv_obj_clear_state(s_time_handles.save, LV_STATE_DISABLED);
            lv_label_set_text(s_time_handles.status,
                              detail && detail[0] ? detail
                                                  : "Time-zone save failed");
            lv_obj_set_style_text_color(
                s_time_handles.status, panel_theme_color(PANEL_COLOR_ERROR), 0);
        }
        return;
    }
    panel_ui_set_timezone(timezone);
    if (s_view == VIEW_TIME_SETTINGS) panel_ui_create_settings(NULL);
}

static void create_dashboard_view(void)
{
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DASHBOARD;
    s_board_list_from_settings = false;
    s_dashboard_opened = true;
    panel_dashboard_tile_t tiles[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    panel_dashboard_tile_handles_t
        handles[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    size_t control_indices[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    size_t visible_count = 0;
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        if (!dashboard_control_visible(&s_dashboard_controls[index])) continue;
        panel_dashboard_tile_t *tile = &tiles[visible_count];
        tile->name = s_dashboard_controls[index].feature.name;
        tile->slot = s_dashboard_controls[index].slot;
        tile->is_on =
            s_dashboard_controls[index].feature.numeric_state == 100;
        tile->interactive = s_dashboard_controls[index].feature.milestone_binary_control;
        tile->has_temperature =
            s_dashboard_controls[index].has_temperature;
        tile->has_humidity =
            s_dashboard_controls[index].has_humidity;
        tile->temperature = s_dashboard_controls[index].temperature;
        tile->humidity = s_dashboard_controls[index].humidity;
        tile->visual = panel_feature_visual_for(
            &s_dashboard_controls[index].feature);
        tile->event_user_data = (void *)(uintptr_t)index;
        control_indices[visible_count++] = index;
    }
    panel_dashboard_view_create(
        s_dashboard_wifi_online, tiles, visible_count,
        s_color_scheme, navigation_menu_event, dashboard_appearance_event,
        dashboard_tile_event, dashboard_long_press_event,
        dashboard_has_saved_controls() ? NULL : navigation_add_board_event,
        dashboard_updates_event,
        handles,
        &s_status_badge, &s_session_badge, &s_theme_button, &s_firmware_label,
        &s_environment_handles);
    panel_dashboard_bind_temperature(&s_environment_handles, local_temperature_event);
    render_dashboard_firmware();
    for (size_t index = 0; index < visible_count; ++index) {
        dashboard_control_t *control =
            &s_dashboard_controls[control_indices[index]];
        control->tile = handles[index];
        render_dashboard_control_state(control);
    }
    update_dashboard_health_badge();
    panel_dashboard_view_set_environment(&s_environment_handles,
                                         &s_environment);
    refresh_actuator_interactivity();
}

static void create_arrange_view(bool capture_original)
{
    if (s_dashboard_control_count == 0) {
        create_dashboard_view();
        return;
    }
    if (capture_original) {
        s_arrange_original_count = s_dashboard_control_count;
        memset(s_arrange_original_order, 0,
               sizeof(s_arrange_original_order));
        for (size_t index = 0; index < s_dashboard_control_count; ++index) {
            strlcpy(s_arrange_original_order[index].hardware_id,
                    s_dashboard_controls[index].hardware_id,
                    sizeof(s_arrange_original_order[index].hardware_id));
            strlcpy(s_arrange_original_order[index].stable_id,
                    s_dashboard_controls[index].feature.id,
                    sizeof(s_arrange_original_order[index].stable_id));
            s_arrange_original_order[index].slot =
                s_dashboard_controls[index].slot;
        }
        s_arrange_dirty = false;
        s_arrange_saving = false;
    }
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DASHBOARD_ARRANGE;
    panel_arrange_tile_t tiles[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        tiles[index].name = s_dashboard_controls[index].feature.name;
        tiles[index].slot = s_dashboard_controls[index].slot;
        tiles[index].offline =
            easyiot_session_state_is_unreachable(
                s_dashboard_controls[index].session_state);
        tiles[index].event_user_data = (void *)(uintptr_t)index;
    }
    panel_arrange_view_create(
        tiles, s_dashboard_control_count, s_arrange_dirty, s_arrange_saving,
        arrange_cancel_event, arrange_save_event, arrange_tile_event,
        &s_arrange_handles);
}

void panel_ui_apply_environment_event(const panel_environment_event_t *event)
{
    if (!event) return;
    if (event->state == PANEL_ENVIRONMENT_STALE &&
        (unsigned)event->reading.kind < 4U) {
        s_environment.stale[event->reading.kind] = true;
        if (event->reading.kind == PANEL_ENVIRONMENT_TEMPERATURE)
            record_temperature_gap(&s_local_temperature_history);
    } else if (event->state == PANEL_ENVIRONMENT_READING &&
               (unsigned)event->reading.kind < 4U) {
        const size_t index = (size_t)event->reading.kind;
        if (event->reading.kind == PANEL_ENVIRONMENT_TEMPERATURE)
            record_sensor_point(&s_local_temperature_history,
                                (lv_coord_t)lroundf(event->reading.value * 10.0f));
        s_environment.values[index] = event->reading.value;
        s_environment.valid[index] = true;
        s_environment.stale[index] = false;
    } else {
        return;
    }
    if (s_view == VIEW_DASHBOARD)
        panel_dashboard_view_set_environment(&s_environment_handles,
                                             &s_environment);
}

static void redraw_dashboard_layout(void)
{
    if (s_navigation_overlay) s_dashboard_redraw_due = true;
    else create_dashboard_view();
}

static void merge_dashboard(const char *hardware_id,
                            const easyiot_feature_t *features,
                            size_t feature_count, bool navigate)
{
    if (!hardware_id || !hardware_id[0]) return;
    // Do not mutate the temporary ordering transaction underneath a drag or an
    // in-flight Save. Session state events still update controls by composite
    // identity; authenticated metadata will refresh again after leaving Arrange.
    if (s_view == VIEW_DASHBOARD_ARRANGE) return;
    easyiot_feature_t selected[PANEL_UI_DASHBOARD_CONTROL_MAX];
    const size_t selected_count = features && feature_count > 0
        ? dashboard_collect_supported_features(
              features, feature_count, selected, PANEL_UI_DASHBOARD_CONTROL_MAX)
        : 0;

    // Refresh matching controls in place so an authenticated metadata refresh
    // cannot silently reorder a multi-board dashboard. Removed stable IDs drop
    // out; newly selected IDs append after the existing global order.
    static dashboard_control_t previous[PANEL_UI_DASHBOARD_CONTROL_MAX];
    const size_t previous_count = s_dashboard_control_count;
    memcpy(previous, s_dashboard_controls,
           previous_count * sizeof(previous[0]));
    bool selected_used[PANEL_UI_DASHBOARD_CONTROL_MAX] = {false};
    bool layout_changed = false;
    size_t write = 0;
    for (size_t index = 0; index < previous_count; ++index) {
        if (strcmp(previous[index].hardware_id, hardware_id) != 0) {
            s_dashboard_controls[write++] = previous[index];
            continue;
        }
        size_t match = selected_count;
        for (size_t candidate = 0; candidate < selected_count; ++candidate) {
            if (!selected_used[candidate] &&
                strcmp(previous[index].feature.id,
                       selected[candidate].id) == 0) {
                match = candidate;
                break;
            }
        }
        if (match == selected_count) {
            layout_changed = true;
            continue;
        }
        selected_used[match] = true;
        dashboard_control_t refreshed = previous[index];
        const easyiot_feature_t *next = &selected[match];
        if (panel_feature_tile_layout_changed(&refreshed.feature, next))
            layout_changed = true;
        refreshed.feature = *next;
        s_dashboard_controls[write++] = refreshed;
    }
    s_dashboard_control_count = write;
    for (size_t index = 0;
         index < selected_count &&
         s_dashboard_control_count < PANEL_UI_DASHBOARD_CONTROL_MAX;
         ++index) {
        if (selected_used[index]) continue;
        layout_changed = true;
        dashboard_control_t *control =
            &s_dashboard_controls[s_dashboard_control_count++];
        memset(control, 0, sizeof(*control));
        strlcpy(control->hardware_id, hardware_id,
                sizeof(control->hardware_id));
        control->feature = selected[index];
        bool occupied[PANEL_UI_DASHBOARD_CONTROL_MAX] = {false};
        for (size_t existing = 0; existing < s_dashboard_control_count;
             ++existing) {
            const uint8_t slot = s_dashboard_controls[existing].slot;
            if (slot > 0 && slot <= PANEL_UI_DASHBOARD_CONTROL_MAX)
                occupied[slot - 1] = true;
        }
        for (size_t slot = 0; slot < PANEL_UI_DASHBOARD_CONTROL_MAX; ++slot)
            if (!occupied[slot]) {
                control->slot = (uint8_t)(slot + 1);
                break;
            }
        control->session_role = PANEL_STATUS_HEALTHY;
        control->session_state = EASYIOT_SESSION_CONFIG_READY;
    }
    if (navigate && s_view != VIEW_DASHBOARD) {
        create_dashboard_view();
        return;
    }
    if (s_view != VIEW_DASHBOARD) return;
    if (layout_changed) {
        redraw_dashboard_layout();
        return;
    }
    if (s_dashboard_redraw_due) return;
    // Metadata can arrive between touch-down and release, even during a command.
    // Only the confirmed value of an existing tile needs repainting here.
    for (size_t i = 0; i < s_dashboard_control_count; ++i)
        if (previous[i].feature.numeric_state != s_dashboard_controls[i].feature.numeric_state)
            render_dashboard_control_state(&s_dashboard_controls[i]);
}

void panel_ui_merge_dashboard(const char *hardware_id,
                              const easyiot_feature_t *features,
                              size_t feature_count)
{
    merge_dashboard(hardware_id, features, feature_count, true);
}

void panel_ui_refresh_dashboard(const char *hardware_id,
                                const easyiot_feature_t *features,
                                size_t feature_count)
{
    merge_dashboard(hardware_id, features, feature_count, false);
}

void panel_ui_apply_discovery_event(const easyiot_discovery_event_t *event)
{
    if (!event || !s_dashboard_wifi_online || event->network_id != s_current_network_id) return;
    s_discovery_state = event->state;
    s_device_count = 0;
    memset(s_device_discovered, 0, sizeof(s_device_discovered));
    if (event->state == EASYIOT_DISCOVERY_RESULTS) {
        s_device_count = event->list.count > EASYIOT_DISCOVERY_MAX
                             ? EASYIOT_DISCOVERY_MAX
                             : event->list.count;
        memcpy(s_devices, event->list.devices,
               s_device_count * sizeof(s_devices[0]));
        for (size_t index = 0; index < s_device_count; ++index)
            s_device_discovered[index] = true;
    }

    if (s_view == VIEW_BOARD_DETAIL && event->state != EASYIOT_DISCOVERY_SCANNING) {
        size_t index = panel_ui_device_index_by_id(s_devices, s_device_count,
                                                    s_selected_device.hardware_id);
        s_selected_discovered = index < s_device_count;
        if (s_selected_discovered) s_selected_device = s_devices[index];
        panel_board_detail_update_identity(&s_board_detail, &s_selected_device,
                                           s_selected_discovered);
        refresh_board_offers(NULL);
    }

    // Keep the latest scan even if it finishes while another view is open.
    // A running or failed scan clears discovery rows and keeps saved fallbacks.
    if (s_view == VIEW_DEVICE_DISCOVERY && s_device_list) {
        merge_saved_devices();
        render_device_rows();
    }
}

static void update_dashboard_session(const easyiot_session_event_t *event)
{
    if (!event->hardware_id[0]) return;
    const bool showing_device_list = s_view == VIEW_DEVICE_DISCOVERY;
    const size_t visible_before = s_view == VIEW_DASHBOARD
                                      ? dashboard_visible_control_count()
                                      : 0;
    const bool showing_saved_boards =
        showing_device_list && s_devices_tab == PANEL_DEVICES_TAB_DASHBOARD;
    panel_session_status_t row_before = {0};
    const bool row_was_known = showing_saved_boards &&
        dashboard_device_session_status(event->hardware_id, &row_before);
    dashboard_control_t *matched = NULL;
    if (event->stable_id[0]) {
        for (size_t index = 0; index < s_dashboard_control_count; ++index) {
            if (dashboard_identity_matches(
                    event->hardware_id, event->stable_id,
                    s_dashboard_controls[index].hardware_id,
                    s_dashboard_controls[index].feature.id)) {
                matched = &s_dashboard_controls[index];
                break;
            }
        }
        if (!matched) return;
    }
    if (matched && event->has_actual_state &&
        (event->actual_state == 0 || event->actual_state == 100))
        matched->feature.numeric_state = event->actual_state;
    if (matched && easyiot_feature_is_climate_sensor(&matched->feature)) {
        if (event->has_temperature) {
            matched->has_temperature = true;
            matched->temperature = event->temperature;
        }
        if (event->has_humidity) {
            matched->has_humidity = true;
            matched->humidity = event->humidity;
        }
    }

    const bool block_device =
        event->state == EASYIOT_SESSION_AUTH_FAILED ||
        event->state == EASYIOT_SESSION_CAPACITY_REACHED ||
        easyiot_session_state_is_unreachable(event->state) ||
        event->state == EASYIOT_SESSION_UNSUPPORTED_FEATURES ||
        event->state == EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR ||
        event->state == EASYIOT_SESSION_PROTOCOL_ERROR;
    const bool unblock_device =
        event->state == EASYIOT_SESSION_CONFIG_READY ||
        event->state == EASYIOT_SESSION_CONFIG_REFRESHED ||
        event->state == EASYIOT_SESSION_LIVE_ONLINE ||
        event->state == EASYIOT_SESSION_LIVE_UPDATE ||
        event->state == EASYIOT_SESSION_COMMAND_CONFIRMED;
    if (block_device || unblock_device) {
        for (size_t index = 0; index < s_dashboard_control_count; ++index)
            if (strcmp(event->hardware_id,
                       s_dashboard_controls[index].hardware_id) == 0)
                s_dashboard_controls[index].session_blocked = block_device;
    }
    switch (event->state) {
    case EASYIOT_SESSION_COMMAND_PENDING:
        if (matched) matched->command_pending = true;
        break;
    case EASYIOT_SESSION_COMMAND_CONFIRMED:
    case EASYIOT_SESSION_COMMAND_UNCONFIRMED:
    case EASYIOT_SESSION_AUTH_FAILED:
    case EASYIOT_SESSION_BUSY:
        if (matched) matched->command_pending = false;
        break;
    case EASYIOT_SESSION_HTTP_ERROR:
        if (matched) {
            matched->command_pending = false;
            break;
        }
        if (!showing_device_list) return;
        break;
    case EASYIOT_SESSION_CONFIG_READY:
        // An authenticated configuration restores Home before the live stream opens.
        break;
    case EASYIOT_SESSION_AUTHENTICATING:
    case EASYIOT_SESSION_RESPONSE_TOO_LARGE:
    case EASYIOT_SESSION_IDENTITY_MISMATCH:
        if (!showing_device_list) return;
        break;
    default:
        break;
    }

    const panel_session_status_t session_status =
        panel_ui_session_status(event->state);
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        dashboard_control_t *control = &s_dashboard_controls[index];
        if ((matched && control == matched) ||
            (!matched &&
             strcmp(event->hardware_id, control->hardware_id) == 0)) {
            control->session_role = session_status.role;
            control->session_state = event->state;
        }
    }
    if (showing_device_list) {
        if (showing_saved_boards) {
            panel_session_status_t row_after = {0};
            const bool row_is_known = dashboard_device_session_status(
                event->hardware_id, &row_after);
            if (row_was_known != row_is_known ||
                (row_is_known && row_was_known &&
                 (row_before.role != row_after.role ||
                  strcmp(row_before.text, row_after.text) != 0)))
                render_device_rows();
        }
        return;
    }
    if (s_view != VIEW_DASHBOARD)
        return;
    if (visible_before != dashboard_visible_control_count()) {
        redraw_dashboard_layout();
        return;
    }
    if (s_dashboard_redraw_due) return;
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        dashboard_control_t *control = &s_dashboard_controls[index];
        if (matched && control != matched) continue;
        if (!matched &&
            strcmp(event->hardware_id, control->hardware_id) != 0)
            continue;
        render_dashboard_control_state(control);
    }
    update_dashboard_health_badge();
    refresh_actuator_interactivity();
}

void panel_ui_apply_session_event(const easyiot_session_event_t *event)
{
    if (!event) return;
    if (event->state == EASYIOT_SESSION_LIVE_UPDATE && event->has_temperature) {
        for (size_t index = 0; index < s_dashboard_control_count; ++index) {
            const dashboard_control_t *control = &s_dashboard_controls[index];
            if (!easyiot_feature_is_climate_sensor(&control->feature) ||
                !dashboard_identity_matches(
                    event->hardware_id, event->stable_id, control->hardware_id,
                    control->feature.id))
                continue;
            sensor_history_t *history = sensor_history_for(control);
            if (history)
                record_sensor_point(history,
                    (lv_coord_t)lroundf(event->temperature * 10.0f));
            break;
        }
    } else if (event->hardware_id[0] &&
               (event->state == EASYIOT_SESSION_LIVE_RECONNECTING ||
                event->state == EASYIOT_SESSION_PROTOCOL_ERROR ||
                easyiot_session_state_is_unreachable(event->state))) {
        mark_sensor_history_gap(event->hardware_id);
    }

    update_dashboard_session(event);
    if (s_view != VIEW_DEVICE_LOGIN || !s_status_detail ||
        !panel_ui_login_event_matches(s_selected_device.hardware_id,
                                      event->hardware_id,
                                      event->state,
                                      event->automatic_restore))
        return;
    uint32_t color = COLOR_ERROR;
    const char *badge = "ERROR";
    if (event->state == EASYIOT_SESSION_AUTHENTICATING) {
        color = COLOR_WARNING;
        badge = "CHECKING";
    } else if (event->state == EASYIOT_SESSION_CONFIG_READY) {
        color = COLOR_OK;
        badge = "CONNECTED";
    } else if (event->state == EASYIOT_SESSION_AUTH_FAILED) {
        badge = "AUTH FAILED";
    } else if (event->state == EASYIOT_SESSION_BUSY) {
        color = COLOR_WARNING;
        badge = "BUSY";
    } else if (event->state == EASYIOT_SESSION_CAPACITY_REACHED) {
        color = COLOR_WARNING;
        badge = "LIMIT";
    } else if (event->state == EASYIOT_SESSION_UNSUPPORTED_FEATURES) {
        color = COLOR_WARNING;
        badge = "UNSUPPORTED";
    } else if (easyiot_session_state_is_unreachable(event->state)) {
        const panel_session_status_t status =
            panel_ui_session_status(event->state);
        badge = status.text;
        color = status.role == PANEL_STATUS_WARNING ? COLOR_WARNING
              : status.role == PANEL_STATUS_ERROR ? COLOR_ERROR
                                                   : COLOR_MUTED;
    }
    if (s_status_badge) {
        lv_label_set_text(s_status_badge, badge);
        lv_obj_set_style_text_color(s_status_badge, panel_theme_color(color), 0);
        lv_obj_set_style_border_color(s_status_badge, panel_theme_color(color), 0);
    }
    if (event->state == EASYIOT_SESSION_CONFIG_READY) {
        char detail[96];
        snprintf(detail, sizeof(detail), "%u features, %u dashboard choices",
                 (unsigned)event->feature_count,
                 (unsigned)event->dashboard_feature_count);
        lv_label_set_text(s_status_detail, detail);
    } else {
        lv_label_set_text(s_status_detail,
                          event->detail[0] ? event->detail : "Device error");
    }
    lv_obj_set_style_text_color(s_status_detail, panel_theme_color(color), 0);
    if (event->state == EASYIOT_SESSION_AUTHENTICATING ||
        event->state == EASYIOT_SESSION_CONFIG_READY) {
        lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
        if (s_keyboard) lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_state(s_connect_button, LV_STATE_DISABLED);
        if (event->state == EASYIOT_SESSION_AUTH_FAILED && s_keyboard) {
            lv_keyboard_set_textarea(s_keyboard, s_password_input);
            lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(s_keyboard);
        }
    }
}

void panel_ui_show_wifi_request_error(const char *detail)
{
    if (s_view != VIEW_WIFI_SETUP || !s_status_detail) return;
    lv_label_set_text(s_status_detail, detail);
    lv_obj_set_style_text_color(s_status_detail, panel_theme_color(COLOR_ERROR), 0);
    if (s_wifi_setup_page == PANEL_WIFI_SETUP_SCAN && s_network_dropdown &&
        s_access_point_count == 0)
        lv_dropdown_set_options(s_network_dropdown, "Scan unavailable");
}

void panel_ui_apply_wifi_event(const panel_wifi_event_t *event, panel_wifi_view_t destination)
{
    if (event == NULL) return;
    s_wifi_state = event->state;
    if (!event->scan_complete)
        strlcpy(s_wifi_status_detail, event->detail, sizeof(s_wifi_status_detail));
    else
        s_wifi_status_detail[0] = '\0';
    const bool dashboard_was_online = s_dashboard_wifi_online;
    // A station scan also runs while associated. Preserve the last link state
    // until the Wi-Fi manager reports a connection or disconnection.
    if (event->state != PANEL_WIFI_SCANNING)
        s_dashboard_wifi_online = event->state == PANEL_WIFI_ONLINE;
    const bool network_changed = event->state == PANEL_WIFI_ONLINE && event->network_id &&
        s_current_network_id && event->network_id != s_current_network_id;
    if (event->state == PANEL_WIFI_ONLINE && event->network_id)
        s_current_network_id = event->network_id;
    if ((dashboard_was_online && !s_dashboard_wifi_online) || network_changed) {
        if (s_confirming_panel_install || s_forget_network_id) close_confirmation_dialog();
        s_device_count = 0;
        memset(s_device_discovered, 0, sizeof(s_device_discovered));
        s_discovery_state = EASYIOT_DISCOVERY_RESULTS;
        if (s_view == VIEW_BOARD_DETAIL) {
            s_selected_discovered = false;
            panel_board_detail_update_identity(&s_board_detail, &s_selected_device, false);
            refresh_board_offers(NULL);
        }
    }
    if (s_dashboard_wifi_online && !s_release_check_timer)
        s_release_check_timer = lv_timer_create(check_for_release,
                                                RELEASE_INITIAL_DELAY_MS, NULL);
    if (dashboard_was_online && !s_dashboard_wifi_online)
        mark_sensor_history_gap(NULL);
    const bool portal_was_active = s_wifi_portal_active;
    s_wifi_portal_active = event->portal_active;
    if (event->portal_active) {
        strlcpy(s_wifi_portal_ssid, event->portal_ssid,
                sizeof(s_wifi_portal_ssid));
        strlcpy(s_wifi_portal_code, event->portal_code,
                sizeof(s_wifi_portal_code));
    } else {
        memset(s_wifi_portal_ssid, 0, sizeof(s_wifi_portal_ssid));
        memset(s_wifi_portal_code, 0, sizeof(s_wifi_portal_code));
    }

    /* Forgetting a connected network starts the phone portal asynchronously.
     * The Methods page may already be visible at that point, so its initially
     * hidden identity labels must be rebuilt when portal availability changes.
     * Re-rendering does not restart the AP or generate a different setup code. */
    const bool in_wifi = s_view == VIEW_WIFI_SETUP;
    const bool home_requested = destination == PANEL_WIFI_VIEW_HOME;
    const bool open_home = in_wifi
        ? panel_ui_wifi_open_home(s_wifi_setup_page, home_requested, dashboard_return_available(), event->state)
        : home_requested;
    if (open_home) {
        create_dashboard_view();
        return;
    }
    if (destination == PANEL_WIFI_VIEW_SETUP && !in_wifi) {
        open_wifi_setup(false, panel_ui_wifi_page_after_state(PANEL_WIFI_SETUP_METHODS, event->state));
    } else if (s_view == VIEW_WIFI_SETUP &&
        panel_ui_wifi_methods_need_refresh(s_wifi_setup_page,
                                           portal_was_active,
                                           s_wifi_portal_active)) {
        render_wifi_setup();
    }
    if (s_view == VIEW_UPDATES) {
        if (dashboard_was_online != s_dashboard_wifi_online)
            panel_updates_view_render(&s_updates_handles, &s_update_result,
                                      s_dashboard_wifi_online);
        return;
    }
    if (s_status_badge == NULL) return;

    if (s_view == VIEW_DASHBOARD) {
        if (dashboard_was_online != s_dashboard_wifi_online) {
            redraw_dashboard_layout();
        } else {
            panel_dashboard_view_style_wifi(s_status_badge,
                                            s_dashboard_wifi_online);
            refresh_actuator_interactivity();
        }
        return;
    }

    if (s_view == VIEW_SETTINGS || s_view == VIEW_DEVICE_DISCOVERY) {
        if (s_view == VIEW_DEVICE_DISCOVERY &&
            (dashboard_was_online != s_dashboard_wifi_online || network_changed)) {
            merge_saved_devices();
            render_device_rows();
            if (s_device_rescan) {
                if (s_dashboard_wifi_online) lv_obj_clear_state(s_device_rescan, LV_STATE_DISABLED);
                else lv_obj_add_state(s_device_rescan, LV_STATE_DISABLED);
            }
        }
        uint32_t color = COLOR_WARNING;
        if (s_dashboard_wifi_online)
            color = COLOR_OK;
        else if (event->state == PANEL_WIFI_AUTH_FAILED ||
                 event->state == PANEL_WIFI_FAILED)
            color = COLOR_ERROR;
        else if (event->state == PANEL_WIFI_UNCONFIGURED)
            color = COLOR_MUTED;
        lv_label_set_text(s_status_badge,
                          s_view == VIEW_DEVICE_DISCOVERY
                              ? (s_dashboard_wifi_online
                                     ? "ONLINE"
                                     : "OFFLINE")
                              : LV_SYMBOL_WIFI);
        panel_theme_style_badge(s_status_badge, (panel_color_t)color);
        return;
    }

    if (s_view != VIEW_WIFI_SETUP) return;
    const panel_wifi_setup_page_t next_page =
        panel_ui_wifi_page_after_state(s_wifi_setup_page, event->state);
    if (next_page != s_wifi_setup_page) {
        s_wifi_setup_page = next_page;
        render_wifi_setup();
        if (next_page == PANEL_WIFI_SETUP_CREDENTIALS && event->state == PANEL_WIFI_AUTH_FAILED)
            show_input_keyboard(s_password_input);
    }

    update_status(event->state, event->detail);
    if (s_view != VIEW_WIFI_SETUP ||
        s_wifi_setup_page != PANEL_WIFI_SETUP_SCAN || !s_network_dropdown) {
        return;
    }

    if (!event->scan_complete) {
        if (event->state == PANEL_WIFI_FAILED && !s_access_point_count)
            lv_dropdown_set_options(s_network_dropdown, "Scan unavailable");
        return;
    }
    s_access_point_count = event->access_point_count;
    if (s_access_point_count > PANEL_WIFI_SCAN_RESULT_MAX) {
        s_access_point_count = PANEL_WIFI_SCAN_RESULT_MAX;
    }
    memset(s_access_points, 0, sizeof(s_access_points));
    if (s_access_point_count > 0)
        memcpy(s_access_points, event->access_points,
               s_access_point_count * sizeof(s_access_points[0]));

    s_wifi_selected_index = 0;
    render_wifi_scan_choices();
}
