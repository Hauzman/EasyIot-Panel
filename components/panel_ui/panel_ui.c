#include "panel_ui.h"

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "dashboard_model.h"
#include "panel_dashboard_view.h"
#include "panel_devices_view.h"
#include "panel_device_setup_view.h"
#include "panel_feature_selector_view.h"
#include "panel_diagnostics_view.h"
#include "panel_settings_view.h"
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
    VIEW_DEVICE_LOGIN,
    VIEW_DEVICE_FEATURES,
    VIEW_DASHBOARD,
    VIEW_SETTINGS,
    VIEW_DIAGNOSTICS,
} panel_view_t;

typedef struct {
    char hardware_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
    easyiot_feature_t feature;
    panel_dashboard_tile_handles_t tile;
    bool session_blocked;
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
static lv_obj_t *s_port_input;
static lv_obj_t *s_connect_button;
static lv_obj_t *s_forget_button;
static lv_obj_t *s_keyboard;
static lv_obj_t *s_device_list;
static lv_obj_t *s_device_row_status[DEVICE_LIST_MAX];
static lv_obj_t *s_session_badge;
static panel_dashboard_environment_handles_t s_environment_handles;
static panel_dashboard_environment_t s_environment;
static panel_wifi_access_point_t s_access_points[PANEL_WIFI_SCAN_RESULT_MAX];
static uint8_t s_access_point_count;
static easyiot_discovered_device_t s_devices[DEVICE_LIST_MAX];
static bool s_device_discovered[DEVICE_LIST_MAX];
static easyiot_discovered_device_t s_selected_device;
static size_t s_device_count;
static dashboard_control_t
    s_dashboard_controls[PANEL_UI_DASHBOARD_CONTROL_MAX];
static size_t s_dashboard_control_count;
static bool s_command_pending;
static bool s_dashboard_wifi_online;
static bool s_dashboard_available;
static char s_feature_device_id[EASYIOT_SESSION_HARDWARE_ID_MAX + 1];
static easyiot_feature_t s_feature_options[EASYIOT_FEATURE_MAX];
static lv_obj_t *s_feature_checks[EASYIOT_FEATURE_MAX];
static size_t s_feature_option_count;
static lv_obj_t *s_feature_status;
static lv_obj_t *s_feature_apply_button;
static size_t s_feature_selection_limit;
static panel_devices_tab_t s_devices_tab = PANEL_DEVICES_TAB_DISCOVER;
static lv_obj_t *s_navigation_overlay;

static void create_dashboard_view(void);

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

void panel_ui_set_dashboard_available(bool available)
{
    s_dashboard_available = available;
}

static bool dashboard_return_available(void)
{
    return s_dashboard_available || s_dashboard_control_count > 0;
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text,
                              const lv_font_t *font, uint32_t color)
{
    return panel_widget_label(parent, text, font, color);
}

static void update_dashboard_health_badge(void)
{
    if (!s_session_badge) return;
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
    panel_dashboard_view_set_health(s_session_badge, health);
}

static void clear_view_handles(void)
{
    s_status_badge = NULL;
    s_status_detail = NULL;
    s_network_dropdown = NULL;
    s_ssid_input = NULL;
    s_password_input = NULL;
    s_username_input = NULL;
    s_host_input = NULL;
    s_port_input = NULL;
    s_connect_button = NULL;
    s_forget_button = NULL;
    s_keyboard = NULL;
    s_device_list = NULL;
    memset(s_device_row_status, 0, sizeof(s_device_row_status));
    panel_startup_view_reset();
    s_session_badge = NULL;
    memset(&s_environment_handles, 0, sizeof(s_environment_handles));
    s_feature_status = NULL;
    s_feature_apply_button = NULL;
    s_navigation_overlay = NULL;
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

static void refresh_actuator_interactivity(void)
{
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        if (!s_dashboard_controls[index].feature.milestone_binary_control)
            continue;
        panel_dashboard_tile_handles_t *tile =
            &s_dashboard_controls[index].tile;
        if (!tile->card) continue;
        const bool disabled = s_command_pending || !s_dashboard_wifi_online ||
                              s_dashboard_controls[index].session_blocked;
        panel_dashboard_view_set_tile_enabled(tile, !disabled);
    }
}

static void style_button(lv_obj_t *button, uint32_t color)
{
    panel_widget_style_button(button, color);
}

static lv_obj_t *create_header(lv_obj_t *screen, bool show_back,
                               lv_event_cb_t back_callback,
                               const char *status, uint32_t status_color,
                               const char *action_symbol,
                               lv_event_cb_t action_callback)
{
    return panel_widget_header(screen, show_back, back_callback, status,
                               status_color, false, action_symbol,
                               action_callback, &s_status_badge);
}

static lv_obj_t *create_page_heading(lv_obj_t *screen, const char *title,
                                     const char *subtitle)
{
    return panel_widget_page_heading(screen, title, subtitle);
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

static void input_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_PRESSED) {
        return;
    }
    lv_obj_t *input = lv_event_get_target(event);
    lv_keyboard_set_mode(s_keyboard,
                         input == s_port_input ? LV_KEYBOARD_MODE_NUMBER
                                               : LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(s_keyboard, input);
    lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_keyboard);

    // Keep confirmation visible above the keyboard. Never expose input text.
    const char *field = input == s_password_input ? "PASSWORD"
                        : input == s_username_input ? "USERNAME"
                        : input == s_host_input ? "HOST"
                        : input == s_port_input ? "PORT"
                                                    : "SSID";
    lv_label_set_text(s_status_badge, field);
    lv_obj_set_style_text_color(s_status_badge, lv_color_hex(COLOR_INFO), 0);
    lv_obj_set_style_border_color(s_status_badge, lv_color_hex(COLOR_INFO), 0);
}

static void dropdown_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED) {
        return;
    }
    const uint16_t selected = lv_dropdown_get_selected(s_network_dropdown);
    if (selected < s_access_point_count) {
        lv_textarea_set_text(s_ssid_input, s_access_points[selected].ssid);
    }
}

static void scan_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED &&
        s_actions.scan_requested != NULL) {
        s_actions.scan_requested(s_actions.context);
    }
}

static void device_scan_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED &&
        s_actions.device_scan_requested != NULL) {
        s_actions.device_scan_requested(s_actions.context);
    }
}

static void devices_discover_tab_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_devices_tab == PANEL_DEVICES_TAB_DISCOVER)
        return;
    s_devices_tab = PANEL_DEVICES_TAB_DISCOVER;
    panel_ui_create_device_discovery(NULL);
}

static void devices_dashboard_tab_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_devices_tab == PANEL_DEVICES_TAB_DASHBOARD)
        return;
    s_devices_tab = PANEL_DEVICES_TAB_DASHBOARD;
    panel_ui_create_device_discovery(NULL);
}

static void create_device_login(const easyiot_discovered_device_t *device);
static void create_manual_endpoint(void);

static void manual_open_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        create_manual_endpoint();
}

static void manual_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        panel_ui_create_device_discovery(NULL);
}

static void manual_continue_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    const char *host = lv_textarea_get_text(s_host_input);
    const char *port_text = lv_textarea_get_text(s_port_input);
    uint16_t port = 0;
    if (!easyiot_session_host_valid(host)) {
        lv_label_set_text(s_status_detail,
                          "Enter a valid hostname or IPv4 address");
        lv_obj_set_style_text_color(s_status_detail,
                                    lv_color_hex(COLOR_ERROR), 0);
        return;
    }
    if (!panel_ui_parse_port(port_text, &port)) {
        lv_label_set_text(s_status_detail, "Port must be between 1 and 65535");
        lv_obj_set_style_text_color(s_status_detail,
                                    lv_color_hex(COLOR_ERROR), 0);
        return;
    }

    easyiot_discovered_device_t manual = {0};
    snprintf(manual.instance, sizeof(manual.instance), "%s", host);
    snprintf(manual.hostname, sizeof(manual.hostname), "%s", host);
    manual.port = port;
    create_device_login(&manual);
}

static void device_row_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    const size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_device_count) return;
    panel_ui_device_summary_t summary = {0};
    if (s_actions.device_summary_requested &&
        s_devices[index].hardware_id[0])
        (void)s_actions.device_summary_requested(
            s_devices[index].hardware_id, &summary, s_actions.context);
    if (s_devices_tab == PANEL_DEVICES_TAB_DISCOVER && summary.saved) {
        s_devices_tab = PANEL_DEVICES_TAB_DASHBOARD;
        panel_ui_create_device_discovery(NULL);
        return;
    }
    create_device_login(&s_devices[index]);
    if (s_actions.saved_device_login_requested &&
        s_actions.saved_device_login_requested(&s_selected_device,
                                               s_actions.context)) {
        lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
        if (s_keyboard) lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

static void device_remove_dashboard_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    const size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_device_count || !s_devices[index].hardware_id[0] ||
        !s_actions.dashboard_selection_saved)
        return;
    const panel_ui_dashboard_save_request_t result =
        s_actions.dashboard_selection_saved(
            s_devices[index].hardware_id, NULL, 0, s_actions.context);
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
    if (s_device_row_status[index]) {
        lv_label_set_text(s_device_row_status[index], status);
        panel_theme_style_badge(s_device_row_status[index], color);
    }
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
                                    lv_color_hex(COLOR_ERROR), 0);
        return;
    }
    s_actions.device_login_requested(&s_selected_device, username,
                                     password ? password : "",
                                     s_actions.context);
    lv_textarea_set_text(s_password_input, "");
    lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
}

static void login_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    if (s_password_input) lv_textarea_set_text(s_password_input, "");
    panel_ui_create_device_discovery(NULL);
}

static void setup_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED &&
        dashboard_return_available())
        create_dashboard_view();
}

static void actuator_control_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_actions.device_control_requested || s_command_pending) {
        return;
    }
    const size_t index = (size_t)(uintptr_t)lv_event_get_user_data(event);
    if (index >= s_dashboard_control_count) return;
    dashboard_control_t *control = &s_dashboard_controls[index];
    if (!control->feature.milestone_binary_control || !control->tile.card ||
        lv_obj_has_state(control->tile.card, LV_STATE_DISABLED))
        return;
    const int32_t requested_state =
        control->feature.numeric_state == 100 ? 0 : 100;
    // Keep the last device-confirmed state visible. The card becomes temporarily
    // non-interactive, but only a later device event may change ON/OFF.
    s_command_pending = true;
    refresh_actuator_interactivity();
    s_actions.device_control_requested(control->hardware_id,
                                       control->feature.id, requested_state,
                                       s_actions.context);
}

static void render_device_rows(void)
{
    if (!s_device_list) return;
    panel_devices_view_item_t items[DEVICE_LIST_MAX] = {0};
    size_t item_count = 0;
    size_t saved_count = 0;
    size_t discovered_count = 0;
    size_t live_count = 0;
    memset(s_device_row_status, 0, sizeof(s_device_row_status));
    for (size_t index = 0; index < s_device_count; ++index) {
        const easyiot_discovered_device_t *device = &s_devices[index];
        panel_ui_device_summary_t summary = {0};
        if (s_actions.device_summary_requested && device->hardware_id[0])
            (void)s_actions.device_summary_requested(
                device->hardware_id, &summary, s_actions.context);
        if (summary.saved) ++saved_count;
        if (s_device_discovered[index]) ++discovered_count;
        const bool visible =
            s_devices_tab == PANEL_DEVICES_TAB_DISCOVER
                ? s_device_discovered[index]
                : summary.saved;
        if (!visible) continue;
        panel_devices_view_item_t *item = &items[item_count++];
        item->device = device;
        item->source_index = index;
        item->saved = summary.saved;
        item->discovered = s_device_discovered[index];
        item->dashboard_control_count =
            summary.dashboard_control_count;
        item->session_known = dashboard_device_session_status(
            device->hardware_id, &item->session_status);
        if (item->session_known &&
            item->session_status.role == PANEL_STATUS_HEALTHY)
            ++live_count;
    }
    const panel_devices_view_handles_t handles = {
        .status = s_status_detail,
        .list = s_device_list,
    };
    panel_devices_view_render(&handles, items, item_count,
                              device_row_event,
                              s_devices_tab == PANEL_DEVICES_TAB_DASHBOARD
                                  ? device_remove_dashboard_event
                                  : NULL,
                              s_device_row_status);
    char detail[80];
    panel_color_t color = PANEL_COLOR_MUTED;
    if (s_devices_tab == PANEL_DEVICES_TAB_DISCOVER) {
        snprintf(detail, sizeof(detail), "%u found by local mDNS",
                 (unsigned)discovered_count);
        color = discovered_count ? PANEL_COLOR_HEALTHY : PANEL_COLOR_WARNING;
    } else {
        snprintf(detail, sizeof(detail), "%u saved  |  %u live",
                 (unsigned)saved_count, (unsigned)live_count);
        color = live_count ? PANEL_COLOR_HEALTHY : PANEL_COLOR_WARNING;
    }
    lv_label_set_text(s_status_detail, detail);
    lv_obj_set_style_text_color(s_status_detail, lv_color_hex(color), 0);
}

static size_t merge_saved_devices(void)
{
    static panel_saved_device_view_t saved[PANEL_DEVICE_CREDENTIAL_MAX];
    memset(saved, 0, sizeof(saved));
    if (!s_actions.saved_devices_requested) return 0;
    const size_t saved_count = s_actions.saved_devices_requested(
        saved, PANEL_DEVICE_CREDENTIAL_MAX, s_actions.context);
    size_t missing_count = 0;
    for (size_t saved_index = 0; saved_index < saved_count; ++saved_index) {
        const panel_saved_device_view_t *candidate = &saved[saved_index];
        bool present = false;
        for (size_t index = 0; index < s_device_count; ++index)
            if (candidate->hardware_id[0] && s_devices[index].hardware_id[0] &&
                strcmp(candidate->hardware_id,
                       s_devices[index].hardware_id) == 0) {
                present = true;
                break;
            }
        if (present || s_device_count >= DEVICE_LIST_MAX) continue;
        easyiot_discovered_device_t *device = &s_devices[s_device_count];
        memset(device, 0, sizeof(*device));
        snprintf(device->instance, sizeof(device->instance), "%s",
                 candidate->display_name[0] ? candidate->display_name
                                            : candidate->host);
        snprintf(device->hostname, sizeof(device->hostname), "%s",
                 candidate->host);
        snprintf(device->hardware_id, sizeof(device->hardware_id), "%s",
                 candidate->hardware_id);
        device->port = candidate->port;
        s_device_discovered[s_device_count] = false;
        ++s_device_count;
    }
    for (size_t index = 0; index < s_device_count; ++index)
        if (!s_device_discovered[index]) ++missing_count;
    return missing_count;
}

static void connect_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_actions.connect_requested == NULL) {
        return;
    }

    const char *ssid = lv_textarea_get_text(s_ssid_input);
    const char *password = lv_textarea_get_text(s_password_input);
    if (ssid == NULL || ssid[0] == '\0') {
        lv_label_set_text(s_status_detail, "Enter or select a network name");
        lv_obj_set_style_text_color(s_status_detail,
                                    lv_color_hex(COLOR_ERROR), 0);
        return;
    }

    s_actions.connect_requested(ssid, password == NULL ? "" : password,
                                s_actions.context);
    lv_textarea_set_text(s_password_input, "");
    lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
}

static void forget_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED &&
        s_actions.forget_requested != NULL) {
        s_actions.forget_requested(s_actions.context);
    }
}

static lv_obj_t *create_input(lv_obj_t *parent, const char *placeholder,
                              lv_coord_t y)
{
    lv_obj_t *input = lv_textarea_create(parent);
    lv_obj_set_pos(input, 22, y);
    lv_obj_set_size(input, 436, 48);
    lv_textarea_set_one_line(input, true);
    lv_textarea_set_max_length(input, PANEL_WIFI_PASSWORD_MAX_LEN);
    lv_textarea_set_placeholder_text(input, placeholder);
    panel_theme_style_field(input);
    lv_obj_add_flag(input, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_set_ext_click_area(input, 8);
    // PRESSED arrives before focus/click processing and does not require a group.
    lv_obj_add_event_cb(input, input_event, LV_EVENT_PRESSED, NULL);
    return input;
}

static void update_status(panel_wifi_state_t state, const char *detail)
{
    const char *label = "OFFLINE";
    uint32_t color = COLOR_MUTED;
    bool controls_disabled = false;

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
        controls_disabled = true;
        break;
    case PANEL_WIFI_ONLINE:
        label = "ONLINE";
        color = COLOR_OK;
        break;
    case PANEL_WIFI_RECONNECTING:
        label = "RECONNECTING";
        color = COLOR_WARNING;
        controls_disabled = true;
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
    lv_obj_set_style_text_color(s_status_badge, lv_color_hex(color), 0);
    lv_obj_set_style_border_color(s_status_badge, lv_color_hex(color), 0);
    lv_label_set_text(s_status_detail,
                      detail != NULL && detail[0] != '\0' ? detail : "—");
    lv_obj_set_style_text_color(s_status_detail, lv_color_hex(color), 0);

    if (s_view != VIEW_WIFI_SETUP) {
        return;
    }

    if (controls_disabled) {
        lv_obj_add_state(s_connect_button, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(s_connect_button, LV_STATE_DISABLED);
    }

    if (state == PANEL_WIFI_ONLINE) {
        lv_obj_clear_flag(s_forget_button, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_forget_button, LV_OBJ_FLAG_HIDDEN);
    }

    if (s_keyboard != NULL &&
        (state == PANEL_WIFI_CONNECTING || state == PANEL_WIFI_ONLINE ||
         state == PANEL_WIFI_RECONNECTING)) {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(s_ssid_input, LV_STATE_FOCUSED);
        lv_obj_clear_state(s_password_input, LV_STATE_FOCUSED);
    } else if (s_keyboard != NULL && state == PANEL_WIFI_AUTH_FAILED) {
        lv_keyboard_set_textarea(s_keyboard, s_password_input);
        lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(s_keyboard);
    }
}

void panel_ui_create_wifi_setup(const panel_ui_actions_t *actions)
{
    if (actions != NULL) {
        s_actions = *actions;
    }

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_WIFI_SETUP;
    panel_theme_apply_screen(screen);

    create_header(screen, dashboard_return_available(), setup_back_event,
                  "OFFLINE", COLOR_MUTED, NULL, NULL);
    create_page_heading(screen, LV_SYMBOL_WIFI "  WI-FI",
                        "Connect this panel to the local network");

    s_network_dropdown = lv_dropdown_create(screen);
    lv_obj_set_pos(s_network_dropdown, PAGE_MARGIN, 116);
    lv_obj_set_size(s_network_dropdown, 332, 46);
    lv_dropdown_set_options(s_network_dropdown, "No scan results");
    panel_theme_style_field(s_network_dropdown);
    lv_obj_add_event_cb(s_network_dropdown, dropdown_event,
                        LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *scan_button = lv_btn_create(screen);
    lv_obj_set_pos(scan_button, 358, 116);
    lv_obj_set_size(scan_button, 106, 46);
    style_button(scan_button, COLOR_INFO);
    lv_obj_add_event_cb(scan_button, scan_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *scan_label = create_label(scan_button, "SCAN",
                                        &lv_font_montserrat_14, COLOR_INFO);
    lv_obj_center(scan_label);

    s_ssid_input = create_input(screen, "Network name (SSID)", 172);
    lv_textarea_set_max_length(s_ssid_input, PANEL_WIFI_SSID_MAX_LEN);

    s_password_input = create_input(screen, "Wi-Fi password", 230);
    lv_textarea_set_password_mode(s_password_input, true);
    lv_textarea_set_password_show_time(s_password_input, 700);

    s_status_detail = create_label(screen, "Starting Wi-Fi",
                                   &lv_font_montserrat_14, COLOR_WARNING);
    lv_obj_set_width(s_status_detail, 436);
    lv_obj_set_style_text_align(s_status_detail, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_status_detail, 22, 287);

    s_connect_button = lv_btn_create(screen);
    lv_obj_set_pos(s_connect_button, PAGE_MARGIN, 320);
    lv_obj_set_size(s_connect_button, 300, 56);
    style_button(s_connect_button, COLOR_BRAND);
    lv_obj_add_event_cb(s_connect_button, connect_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *connect_label = create_label(s_connect_button, "CONNECT",
                                           &lv_font_montserrat_20, COLOR_BRAND);
    lv_obj_center(connect_label);

    s_forget_button = lv_btn_create(screen);
    lv_obj_set_pos(s_forget_button, 326, 320);
    lv_obj_set_size(s_forget_button, 138, 56);
    style_button(s_forget_button, COLOR_ERROR);
    lv_obj_add_event_cb(s_forget_button, forget_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *forget_label = create_label(s_forget_button, "FORGET",
                                          &lv_font_montserrat_14, COLOR_ERROR);
    lv_obj_center(forget_label);
    lv_obj_add_flag(s_forget_button, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *note = create_label(
        screen, "Local only - credentials are never shown in logs",
        &lv_font_montserrat_14, COLOR_MUTED);
    lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -16);

    s_keyboard = lv_keyboard_create(screen);
    // The LVGL keyboard constructor is bottom-aligned. Preserve that anchor;
    // set_pos() would be interpreted as an offset and move it off-screen.
    lv_obj_set_size(s_keyboard, 480, 212);
    lv_obj_align(s_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    panel_theme_style_keyboard(s_keyboard);
    lv_keyboard_set_mode(s_keyboard, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(s_keyboard, s_password_input);
    lv_keyboard_set_popovers(s_keyboard, true);
    lv_obj_add_event_cb(s_keyboard, keyboard_event, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(s_keyboard, keyboard_event, LV_EVENT_CANCEL, NULL);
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
        dashboard_return_available(), s_devices_tab, setup_back_event,
        devices_discover_tab_event, devices_dashboard_tab_event,
        manual_open_event, device_scan_event, &handles);
    s_status_detail = handles.status;
    s_device_list = handles.list;
    (void)merge_saved_devices();
    if (s_device_count > 0) {
        render_device_rows();
    } else render_device_rows();
}

static void create_manual_endpoint(void)
{
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_MANUAL_ENDPOINT;
    panel_device_setup_handles_t handles = {0};
    panel_device_setup_view_create_manual(
        manual_back_event, manual_continue_event, input_event, keyboard_event,
        &handles);
    s_host_input = handles.host;
    s_port_input = handles.port;
    s_status_detail = handles.status;
    s_connect_button = handles.connect;
    s_keyboard = handles.keyboard;
}

static void create_device_login(const easyiot_discovered_device_t *device)
{
    if (!device) return;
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
        if (s_feature_checks[index] &&
            lv_obj_has_state(s_feature_checks[index], LV_STATE_CHECKED))
            ++count;
    return count;
}

static void update_feature_capacity_status(bool capacity_reached)
{
    if (!s_feature_status) return;
    char status[80];
    snprintf(status, sizeof(status), "%u selected  |  %u available for device",
             (unsigned)feature_selected_count(),
             (unsigned)s_feature_selection_limit);
    lv_label_set_text(s_feature_status, status);
    lv_obj_set_style_text_color(
        s_feature_status,
        lv_color_hex(capacity_reached ? COLOR_WARNING : COLOR_MUTED), 0);
}

static void feature_checkbox_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_VALUE_CHANGED) return;
    lv_obj_t *check = lv_event_get_target(event);
    if (lv_obj_has_state(check, LV_STATE_CHECKED) &&
        feature_selected_count() > s_feature_selection_limit) {
        lv_obj_clear_state(check, LV_STATE_CHECKED);
        update_feature_capacity_status(true);
        return;
    }
    update_feature_capacity_status(false);
}

static void feature_apply_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    easyiot_feature_t selected[PANEL_UI_DASHBOARD_CONTROL_MAX];
    size_t count = 0;
    for (size_t index = 0; index < s_feature_option_count; ++index) {
        if (s_feature_checks[index] &&
            lv_obj_has_state(s_feature_checks[index], LV_STATE_CHECKED) &&
            count < PANEL_UI_DASHBOARD_CONTROL_MAX)
            selected[count++] = s_feature_options[index];
    }
    const panel_ui_dashboard_save_request_t result =
        s_actions.dashboard_selection_saved
            ? s_actions.dashboard_selection_saved(
                  s_feature_device_id, selected, count, s_actions.context)
            : PANEL_UI_DASHBOARD_SAVE_INVALID;
    if (result != PANEL_UI_DASHBOARD_SAVE_QUEUED) {
        if (s_feature_status) {
            const char *detail = "Invalid dashboard selection";
            if (result == PANEL_UI_DASHBOARD_SAVE_CAPACITY)
                detail = "Dashboard full - remove another control";
            else if (result == PANEL_UI_DASHBOARD_SAVE_BUSY)
                detail = "Save busy - try again";
            lv_label_set_text(s_feature_status, detail);
            lv_obj_set_style_text_color(s_feature_status,
                                        lv_color_hex(COLOR_ERROR), 0);
        }
        return;
    }
    if (s_feature_status) {
        lv_label_set_text(s_feature_status, "Saving dashboard...");
        lv_obj_set_style_text_color(s_feature_status,
                                    lv_color_hex(COLOR_INFO), 0);
    }
    lv_obj_add_state(lv_event_get_target(event), LV_STATE_DISABLED);
}

static void feature_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    panel_ui_device_summary_t summary = {0};
    if (s_feature_device_id[0] && s_actions.device_summary_requested &&
        s_actions.device_session_release_requested &&
        s_actions.device_summary_requested(s_feature_device_id, &summary,
                                           s_actions.context) &&
        summary.dashboard_control_count == 0)
        s_actions.device_session_release_requested(s_feature_device_id,
                                                   s_actions.context);
    if (dashboard_return_available()) create_dashboard_view();
    else panel_ui_create_device_discovery(NULL);
}

void panel_ui_show_device_features(const char *hardware_id,
                                   const char *device_name,
                                   const easyiot_feature_t *features,
                                   size_t feature_count,
                                   bool selection_configured,
                                   size_t selection_limit)
{
    if (!hardware_id || !hardware_id[0] || !features) return;
    strlcpy(s_feature_device_id, hardware_id, sizeof(s_feature_device_id));
    s_feature_option_count = dashboard_collect_supported_features(
        features, feature_count, s_feature_options, EASYIOT_FEATURE_MAX);
    memset(s_feature_checks, 0, sizeof(s_feature_checks));
    s_feature_selection_limit =
        selection_limit < PANEL_UI_DASHBOARD_CONTROL_MAX
            ? selection_limit
            : PANEL_UI_DASHBOARD_CONTROL_MAX;

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DEVICE_FEATURES;
    bool selected[EASYIOT_FEATURE_MAX] = {false};
    size_t initially_selected = 0;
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
        selected[index] = already_selected ||
            (!selection_configured &&
             initially_selected < s_feature_selection_limit);
        if (selected[index]) ++initially_selected;
    }
    panel_feature_selector_handles_t handles = {0};
    panel_feature_selector_view_create(
        device_name, s_feature_options, s_feature_option_count, selected,
        feature_back_event, feature_checkbox_event, feature_apply_event,
        &handles);
    memcpy(s_feature_checks, handles.checks, sizeof(s_feature_checks));
    s_feature_status = handles.status;
    s_feature_apply_button = handles.apply;
    update_feature_capacity_status(false);
}

void panel_ui_apply_dashboard_save_result(
    const char *hardware_id, const easyiot_feature_t *features,
    size_t feature_count, bool saved, const char *detail)
{
    if (!hardware_id || !hardware_id[0]) return;
    if (saved) {
        const bool return_to_devices = s_view == VIEW_DEVICE_DISCOVERY;
        panel_ui_merge_dashboard(hardware_id, features, feature_count);
        if (return_to_devices) panel_ui_create_device_discovery(NULL);
        return;
    }
    if (s_view == VIEW_DEVICE_FEATURES &&
        strcmp(s_feature_device_id, hardware_id) == 0 && s_feature_status) {
        lv_label_set_text(s_feature_status,
                          detail && detail[0] ? detail
                                              : "Dashboard save failed");
        lv_obj_set_style_text_color(s_feature_status,
                                    lv_color_hex(COLOR_ERROR), 0);
        if (s_feature_apply_button)
            lv_obj_clear_state(s_feature_apply_button, LV_STATE_DISABLED);
    }
}

static void settings_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    if (dashboard_return_available())
        create_dashboard_view();
    else
        panel_ui_create_device_discovery(NULL);
}

static void settings_devices_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        panel_ui_create_device_discovery(NULL);
}

static void settings_wifi_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        panel_ui_create_wifi_setup(NULL);
}

static void diagnostics_back_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_CLICKED)
        panel_ui_create_settings(NULL);
}

static void settings_diagnostics_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    panel_ui_diagnostics_t diagnostics = {0};
    if (s_actions.diagnostics_requested)
        s_actions.diagnostics_requested(&diagnostics, s_actions.context);
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DIAGNOSTICS;
    panel_diagnostics_view_create(&diagnostics, diagnostics_back_event);
}

static void navigation_close_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        !s_navigation_overlay)
        return;
    lv_obj_del_async(s_navigation_overlay);
    s_navigation_overlay = NULL;
}

static void navigation_dashboard_event(lv_event_t *event)
{
    navigation_close_event(event);
}

static void navigation_add_board_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
    s_devices_tab = PANEL_DEVICES_TAB_DISCOVER;
    panel_ui_create_device_discovery(NULL);
}

static void navigation_dashboard_boards_event(lv_event_t *event)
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

static lv_obj_t *navigation_button(lv_obj_t *drawer, lv_coord_t y,
                                   const char *text, const char *symbol,
                                   lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(drawer);
    lv_obj_set_pos(button, 14, y);
    lv_obj_set_size(button, 292, 48);
    panel_widget_style_button(button, PANEL_COLOR_MUTED);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    char label[48];
    snprintf(label, sizeof(label), "%s  %s", symbol, text);
    lv_obj_t *value = panel_widget_label(
        button, label, panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_align(value, LV_ALIGN_LEFT_MID, 8, 0);
    return button;
}

static void navigation_menu_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_CLICKED ||
        s_navigation_overlay)
        return;
    lv_obj_t *screen = lv_scr_act();
    s_navigation_overlay = lv_obj_create(screen);
    lv_obj_set_pos(s_navigation_overlay, 0, 0);
    lv_obj_set_size(s_navigation_overlay, SCREEN_WIDTH, 480);
    lv_obj_set_style_radius(s_navigation_overlay, 0, 0);
    lv_obj_set_style_border_width(s_navigation_overlay, 0, 0);
    lv_obj_set_style_pad_all(s_navigation_overlay, 0, 0);
    lv_obj_set_style_bg_color(s_navigation_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_navigation_overlay, LV_OPA_60, 0);
    lv_obj_clear_flag(s_navigation_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_navigation_overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_navigation_overlay, navigation_close_event,
                        LV_EVENT_CLICKED, NULL);

    lv_obj_t *drawer = lv_obj_create(s_navigation_overlay);
    lv_obj_set_pos(drawer, 0, 0);
    lv_obj_set_size(drawer, 326, 480);
    panel_theme_style_surface(drawer, true);
    lv_obj_set_style_radius(drawer, 0, 0);
    lv_obj_set_style_border_side(drawer, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_pad_all(drawer, 0, 0);
    lv_obj_clear_flag(drawer,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_EVENT_BUBBLE);

    lv_obj_t *title = panel_widget_label(
        drawer, "ONOFRE", panel_theme_font_title(), PANEL_COLOR_BRAND);
    lv_obj_set_pos(title, 20, 18);
    lv_obj_t *subtitle = panel_widget_label(
        drawer, "EASYIOT PANEL", panel_theme_font_caption(),
        PANEL_COLOR_MUTED);
    lv_obj_set_pos(subtitle, 20, 47);

    navigation_button(drawer, 82, "Dashboard", LV_SYMBOL_HOME,
                      navigation_dashboard_event);
    navigation_button(drawer, 136, "Add board", LV_SYMBOL_PLUS,
                      navigation_add_board_event);
    navigation_button(drawer, 190, "Dashboard boards", LV_SYMBOL_DIRECTORY,
                      navigation_dashboard_boards_event);
    navigation_button(drawer, 244, "Wi-Fi", LV_SYMBOL_WIFI,
                      settings_wifi_event);
    navigation_button(drawer, 298, "Settings", LV_SYMBOL_SETTINGS,
                      navigation_settings_event);
    navigation_button(drawer, 352, "Diagnostics", LV_SYMBOL_EYE_OPEN,
                      settings_diagnostics_event);

    lv_obj_t *hint = panel_widget_label(
        drawer, "Tap outside to close", panel_theme_font_caption(),
        PANEL_COLOR_MUTED);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_LEFT, 20, -20);
    lv_obj_move_foreground(s_navigation_overlay);
}

void panel_ui_create_settings(const panel_ui_actions_t *actions)
{
    if (actions) s_actions = *actions;

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_SETTINGS;
    panel_settings_view_create(s_dashboard_wifi_online, settings_back_event,
                               settings_devices_event, settings_wifi_event,
                               settings_diagnostics_event);
}

static void create_dashboard_view(void)
{
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    clear_view_handles();
    s_view = VIEW_DASHBOARD;
    panel_dashboard_tile_t tiles[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    panel_dashboard_tile_handles_t
        handles[PANEL_UI_DASHBOARD_CONTROL_MAX] = {0};
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        tiles[index].name = s_dashboard_controls[index].feature.name;
        tiles[index].is_on =
            s_dashboard_controls[index].feature.numeric_state == 100;
        tiles[index].interactive =
            s_dashboard_controls[index].feature.milestone_binary_control;
        tiles[index].has_temperature =
            s_dashboard_controls[index].has_temperature;
        tiles[index].has_humidity =
            s_dashboard_controls[index].has_humidity;
        tiles[index].temperature = s_dashboard_controls[index].temperature;
        tiles[index].humidity = s_dashboard_controls[index].humidity;
        tiles[index].visual = panel_feature_visual_for(
            &s_dashboard_controls[index].feature);
        tiles[index].event_user_data = (void *)(uintptr_t)index;
    }
    panel_dashboard_view_create(
        s_dashboard_wifi_online, tiles, s_dashboard_control_count,
        navigation_menu_event, actuator_control_event, handles, &s_status_badge,
        &s_session_badge, &s_environment_handles);
    for (size_t index = 0; index < s_dashboard_control_count; ++index) {
        s_dashboard_controls[index].tile = handles[index];
        const easyiot_session_state_t state =
            s_dashboard_controls[index].session_state;
        panel_dashboard_view_set_tile_reconnecting(
            &s_dashboard_controls[index].tile,
            state == EASYIOT_SESSION_LIVE_CONNECTING ||
                state == EASYIOT_SESSION_LIVE_RECONNECTING);
    }
    update_dashboard_health_badge();
    panel_dashboard_view_set_environment(&s_environment_handles,
                                         &s_environment);
    refresh_actuator_interactivity();
}

void panel_ui_apply_environment_event(const panel_environment_event_t *event)
{
    if (!event) return;
    if (event->state == PANEL_ENVIRONMENT_STALE &&
        (unsigned)event->reading.kind < 4U) {
        s_environment.stale[event->reading.kind] = true;
    } else if (event->state == PANEL_ENVIRONMENT_READING &&
               (unsigned)event->reading.kind < 4U) {
        const size_t index = (size_t)event->reading.kind;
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

static void merge_dashboard(const char *hardware_id,
                            const easyiot_feature_t *features,
                            size_t feature_count, bool navigate)
{
    if (!hardware_id || !hardware_id[0]) return;
    easyiot_feature_t selected[PANEL_UI_DASHBOARD_CONTROL_MAX];
    const size_t selected_count = features && feature_count > 0
        ? dashboard_collect_supported_features(
              features, feature_count, selected, PANEL_UI_DASHBOARD_CONTROL_MAX)
        : 0;

    // Refresh features already belonging to this authenticated device, remove
    // entries that disappeared, then append new stable IDs without replacing
    // another device's dashboard entries. Preserve live climate readings because
    // current /config omits their state and metadata refresh runs periodically.
    static dashboard_control_t previous[PANEL_UI_DASHBOARD_CONTROL_MAX];
    const size_t previous_count = s_dashboard_control_count;
    memcpy(previous, s_dashboard_controls,
           previous_count * sizeof(previous[0]));
    size_t write = 0;
    for (size_t index = 0; index < previous_count; ++index) {
        dashboard_control_t current = previous[index];
        if (strcmp(current.hardware_id, hardware_id) == 0) continue;
        s_dashboard_controls[write++] = current;
    }
    s_dashboard_control_count = write;
    for (size_t index = 0;
         index < selected_count &&
         s_dashboard_control_count < PANEL_UI_DASHBOARD_CONTROL_MAX;
         ++index) {
        dashboard_control_t *control =
            &s_dashboard_controls[s_dashboard_control_count++];
        memset(control, 0, sizeof(*control));
        strlcpy(control->hardware_id, hardware_id,
                sizeof(control->hardware_id));
        control->feature = selected[index];
        control->session_role = PANEL_STATUS_HEALTHY;
        control->session_state = EASYIOT_SESSION_CONFIG_READY;
        for (size_t prior = 0; prior < previous_count; ++prior) {
            if (!dashboard_identity_matches(
                    hardware_id, selected[index].id,
                    previous[prior].hardware_id,
                    previous[prior].feature.id))
                continue;
            control->has_temperature = previous[prior].has_temperature;
            control->has_humidity = previous[prior].has_humidity;
            control->temperature = previous[prior].temperature;
            control->humidity = previous[prior].humidity;
            control->session_blocked = previous[prior].session_blocked;
            control->session_role = previous[prior].session_role;
            control->session_state = previous[prior].session_state;
            break;
        }
    }
    // Reaching this view requires a successful config response over Wi-Fi.
    s_dashboard_wifi_online = true;
    s_command_pending = false;
    if (navigate || s_view == VIEW_DASHBOARD) {
        if (s_dashboard_control_count > 0)
            create_dashboard_view();
        else
            panel_ui_create_device_discovery(NULL);
    }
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
    if (event == NULL || s_view != VIEW_DEVICE_DISCOVERY ||
        s_status_detail == NULL || s_device_list == NULL) {
        return;
    }

    uint32_t color = COLOR_INFO;
    if (event->state == EASYIOT_DISCOVERY_FAILED) {
        color = COLOR_ERROR;
    } else if (event->state == EASYIOT_DISCOVERY_RESULTS) {
        color = event->list.count > 0 ? COLOR_OK : COLOR_WARNING;
    }
    lv_label_set_text(s_status_detail,
                      event->detail[0] ? event->detail : "Discovery update");
    lv_obj_set_style_text_color(s_status_detail, lv_color_hex(color), 0);

    if (event->state != EASYIOT_DISCOVERY_RESULTS) {
        return;
    }

    s_device_count = event->list.count > EASYIOT_DISCOVERY_MAX
                         ? EASYIOT_DISCOVERY_MAX
                         : event->list.count;
    memcpy(s_devices, event->list.devices,
           s_device_count * sizeof(s_devices[0]));
    memset(s_device_discovered, 0, sizeof(s_device_discovered));
    for (size_t index = 0; index < s_device_count; ++index)
        s_device_discovered[index] = true;
    const size_t missing_count = merge_saved_devices();
    if (missing_count > 0) {
        char detail[64];
        snprintf(detail, sizeof(detail), "%u found; %u saved not discovered",
                 (unsigned)event->list.count, (unsigned)missing_count);
        lv_label_set_text(s_status_detail, detail);
        lv_obj_set_style_text_color(s_status_detail,
                                    lv_color_hex(COLOR_WARNING), 0);
    }
    render_device_rows();
}

void panel_ui_apply_session_event(const easyiot_session_event_t *event)
{
    if (!event) return;
    if (s_view == VIEW_DEVICE_DISCOVERY && event->hardware_id[0]) {
        const panel_session_status_t status =
            panel_ui_session_status(event->state);
        for (size_t index = 0; index < s_dashboard_control_count; ++index) {
            dashboard_control_t *control = &s_dashboard_controls[index];
            if (strcmp(control->hardware_id, event->hardware_id) != 0)
                continue;
            if (event->stable_id[0] &&
                strcmp(control->feature.id, event->stable_id) != 0)
                continue;
            control->session_state = event->state;
            control->session_role = status.role;
        }
        render_device_rows();
        return;
    }
    if (s_view == VIEW_DASHBOARD || s_view == VIEW_SETTINGS) {
        dashboard_control_t *matched = NULL;
        if (event->stable_id[0] && event->hardware_id[0]) {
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
            event->state == EASYIOT_SESSION_OFFLINE ||
            event->state == EASYIOT_SESSION_PROTOCOL_ERROR;
        const bool unblock_device =
            event->state == EASYIOT_SESSION_CONFIG_READY ||
            event->state == EASYIOT_SESSION_CONFIG_REFRESHED ||
            event->state == EASYIOT_SESSION_LIVE_ONLINE ||
            event->state == EASYIOT_SESSION_LIVE_UPDATE ||
            event->state == EASYIOT_SESSION_COMMAND_CONFIRMED;
        if (event->hardware_id[0] && (block_device || unblock_device)) {
            for (size_t index = 0; index < s_dashboard_control_count; ++index)
                if (strcmp(event->hardware_id,
                           s_dashboard_controls[index].hardware_id) == 0)
                    s_dashboard_controls[index].session_blocked = block_device;
        }
        if (event->state == EASYIOT_SESSION_COMMAND_PENDING) {
            s_command_pending = true;
        } else if (event->state == EASYIOT_SESSION_COMMAND_CONFIRMED) {
            s_command_pending = false;
        } else if (event->state == EASYIOT_SESSION_COMMAND_UNCONFIRMED) {
            s_command_pending = false;
        } else if (event->state == EASYIOT_SESSION_CONFIG_REFRESHED) {
        } else if (event->state == EASYIOT_SESSION_LIVE_ONLINE) {
        } else if (event->state == EASYIOT_SESSION_LIVE_UPDATE) {
        } else if (event->state == EASYIOT_SESSION_LIVE_RECONNECTING) {
        } else if (event->state == EASYIOT_SESSION_AUTH_FAILED) {
        } else if (event->state == EASYIOT_SESSION_BUSY) {
        } else if (event->state == EASYIOT_SESSION_OFFLINE) {
        } else if (event->state == EASYIOT_SESSION_PROTOCOL_ERROR) {
        } else if (event->state != EASYIOT_SESSION_LIVE_CONNECTING) {
            return;
        }

        const panel_session_status_t session_status =
            panel_ui_session_status(event->state);
        for (size_t index = 0; index < s_dashboard_control_count; ++index) {
            dashboard_control_t *control = &s_dashboard_controls[index];
            if ((matched && control == matched) ||
                (!matched && event->hardware_id[0] &&
                 strcmp(event->hardware_id, control->hardware_id) == 0)) {
                control->session_role = session_status.role;
                control->session_state = event->state;
            }
        }
        if (s_view == VIEW_SETTINGS) return;
        for (size_t index = 0; index < s_dashboard_control_count; ++index) {
            dashboard_control_t *control = &s_dashboard_controls[index];
            if (matched && control != matched) continue;
            if (!matched && event->hardware_id[0] &&
                strcmp(event->hardware_id, control->hardware_id) != 0)
                continue;
            control->session_role = session_status.role;
            const bool climate =
                easyiot_feature_is_climate_sensor(&control->feature);
            const bool is_on = control->feature.numeric_state == 100;
            uint32_t color = is_on ? COLOR_BRAND : COLOR_MUTED;
            const char *action = is_on ? "Turn off" : "Turn on";
            const bool quiet_reconnect =
                event->state == EASYIOT_SESSION_LIVE_CONNECTING ||
                event->state == EASYIOT_SESSION_LIVE_RECONNECTING;
            if (event->state ==
                       EASYIOT_SESSION_COMMAND_UNCONFIRMED) {
                color = COLOR_ERROR;
                action = "Unconfirmed";
            } else if (event->state == EASYIOT_SESSION_AUTH_FAILED) {
                color = COLOR_ERROR;
                action = "Authentication failed";
            } else if (event->state == EASYIOT_SESSION_BUSY) {
                color = COLOR_WARNING;
                action = "Busy";
            } else if (event->state == EASYIOT_SESSION_OFFLINE) {
                color = COLOR_MUTED;
                action = "Offline";
            } else if (event->state == EASYIOT_SESSION_PROTOCOL_ERROR) {
                color = COLOR_ERROR;
                action = "Stream error";
            }
            const bool exceptional =
                event->state == EASYIOT_SESSION_COMMAND_UNCONFIRMED ||
                event->state == EASYIOT_SESSION_AUTH_FAILED ||
                event->state == EASYIOT_SESSION_BUSY ||
                event->state == EASYIOT_SESSION_OFFLINE ||
                event->state == EASYIOT_SESSION_PROTOCOL_ERROR;
            if (climate) {
                const char *sensor_status = "Waiting for data";
                uint32_t sensor_color =
                    (control->has_temperature || control->has_humidity)
                        ? COLOR_OK
                        : COLOR_INFO;
                bool show_values = true;
                if (event->state == EASYIOT_SESSION_AUTH_FAILED) {
                    sensor_status = "Authentication failed";
                    sensor_color = COLOR_ERROR;
                    show_values = false;
                } else if (event->state == EASYIOT_SESSION_BUSY) {
                    sensor_status = "Busy";
                    sensor_color = COLOR_WARNING;
                    show_values = false;
                } else if (event->state == EASYIOT_SESSION_OFFLINE) {
                    sensor_status = "Offline";
                    sensor_color = COLOR_MUTED;
                    show_values = false;
                } else if (event->state == EASYIOT_SESSION_PROTOCOL_ERROR) {
                    sensor_status = "Stream error";
                    sensor_color = COLOR_ERROR;
                    show_values = false;
                }
                panel_dashboard_view_update_climate(
                    &control->tile,
                    show_values && control->has_temperature,
                    control->temperature,
                    show_values && control->has_humidity,
                    control->humidity, sensor_status, sensor_color,
                    exceptional);
            } else {
                panel_dashboard_view_update_tile(&control->tile, is_on, action,
                                                 color, exceptional);
            }
            panel_dashboard_view_set_tile_reconnecting(&control->tile,
                                                        quiet_reconnect);
        }
        update_dashboard_health_badge();
        refresh_actuator_interactivity();
        return;
    }
    if (s_view != VIEW_DEVICE_LOGIN || !s_status_detail) return;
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
    } else if (event->state == EASYIOT_SESSION_OFFLINE) {
        color = COLOR_MUTED;
        badge = "OFFLINE";
    }
    if (s_status_badge) {
        lv_label_set_text(s_status_badge, badge);
        lv_obj_set_style_text_color(s_status_badge, lv_color_hex(color), 0);
        lv_obj_set_style_border_color(s_status_badge, lv_color_hex(color), 0);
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
    lv_obj_set_style_text_color(s_status_detail, lv_color_hex(color), 0);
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

void panel_ui_apply_wifi_event(const panel_wifi_event_t *event)
{
    if (event == NULL || s_status_badge == NULL) {
        return;
    }

    if (s_view == VIEW_DASHBOARD || s_view == VIEW_SETTINGS) {
        uint32_t color = COLOR_WARNING;
        if (event->state == PANEL_WIFI_ONLINE)
            color = COLOR_OK;
        else if (event->state == PANEL_WIFI_AUTH_FAILED ||
                 event->state == PANEL_WIFI_FAILED)
            color = COLOR_ERROR;
        else if (event->state == PANEL_WIFI_UNCONFIGURED)
            color = COLOR_MUTED;
        s_dashboard_wifi_online = event->state == PANEL_WIFI_ONLINE;
        lv_label_set_text(s_status_badge, LV_SYMBOL_WIFI);
        panel_theme_style_badge(s_status_badge, (panel_color_t)color);
        if (s_view == VIEW_DASHBOARD) refresh_actuator_interactivity();
        return;
    }

    update_status(event->state, event->detail);
    if (s_view != VIEW_WIFI_SETUP || event->access_point_count == 0) {
        return;
    }

    s_access_point_count = event->access_point_count;
    if (s_access_point_count > PANEL_WIFI_SCAN_RESULT_MAX) {
        s_access_point_count = PANEL_WIFI_SCAN_RESULT_MAX;
    }
    memcpy(s_access_points, event->access_points,
           s_access_point_count * sizeof(s_access_points[0]));

    char options[768] = {0};
    size_t used = 0;
    for (uint8_t index = 0; index < s_access_point_count; ++index) {
        const panel_wifi_access_point_t *item = &s_access_points[index];
        const int written = snprintf(options + used, sizeof(options) - used,
                                     "%s%s", index == 0 ? "" : "\n",
                                     item->ssid);
        if (written < 0 || (size_t)written >= sizeof(options) - used) {
            break;
        }
        used += (size_t)written;
    }
    lv_dropdown_set_options(s_network_dropdown, options);
    lv_dropdown_set_selected(s_network_dropdown, 0);
    lv_textarea_set_text(s_ssid_input, s_access_points[0].ssid);
}
