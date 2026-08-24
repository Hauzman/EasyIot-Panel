#include "panel_ui.h"

#include <stdio.h>
#include <string.h>

#include "lvgl.h"

enum {
    COLOR_BACKGROUND = 0x080B0F,
    COLOR_PANEL = 0x0F151C,
    COLOR_PANEL_RAISED = 0x151D26,
    COLOR_LINE = 0x1E2833,
    COLOR_TEXT = 0xDFE7EE,
    COLOR_MUTED = 0x7C8B9A,
    COLOR_BRAND = 0x97D700,
    COLOR_OK = 0x43C78A,
    COLOR_WARNING = 0xF5A623,
    COLOR_ERROR = 0xE5484D,
    COLOR_INFO = 0x5B9BD5,
};

static panel_ui_actions_t s_actions;
static lv_obj_t *s_status_badge;
static lv_obj_t *s_status_detail;
static lv_obj_t *s_network_dropdown;
static lv_obj_t *s_ssid_input;
static lv_obj_t *s_password_input;
static lv_obj_t *s_connect_button;
static lv_obj_t *s_forget_button;
static lv_obj_t *s_keyboard;
static panel_wifi_access_point_t s_access_points[PANEL_WIFI_SCAN_RESULT_MAX];
static uint8_t s_access_point_count;

static void set_border(lv_obj_t *object, uint32_t color)
{
    lv_obj_set_style_border_color(object, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_border_width(object, 1, LV_PART_MAIN);
}

static lv_obj_t *create_label(lv_obj_t *parent, const char *text,
                              const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

static void style_button(lv_obj_t *button, uint32_t color)
{
    lv_obj_set_style_radius(button, 8, LV_PART_MAIN);
    lv_obj_set_style_bg_color(button, lv_color_hex(COLOR_PANEL_RAISED),
                              LV_PART_MAIN);
    set_border(button, color);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN);
}

static void keyboard_event(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(s_ssid_input, LV_STATE_FOCUSED);
        lv_obj_clear_state(s_password_input, LV_STATE_FOCUSED);
    }
}

static void input_event(lv_event_t *event)
{
    if (lv_event_get_code(event) != LV_EVENT_PRESSED) {
        return;
    }
    lv_obj_t *input = lv_event_get_target(event);
    lv_keyboard_set_textarea(s_keyboard, input);
    lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_keyboard);

    // Keep confirmation visible above the keyboard. Never expose input text.
    lv_label_set_text(s_status_badge,
                      input == s_password_input ? "PASSWORD" : "SSID");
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
    lv_obj_set_style_radius(input, 8, LV_PART_MAIN);
    lv_obj_set_style_bg_color(input, lv_color_hex(COLOR_BACKGROUND),
                              LV_PART_MAIN);
    lv_obj_set_style_text_color(input, lv_color_hex(COLOR_TEXT), LV_PART_MAIN);
    lv_obj_set_style_text_font(input, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(input, lv_color_hex(COLOR_MUTED),
                                LV_PART_TEXTAREA_PLACEHOLDER);
    set_border(input, COLOR_LINE);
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
    memset(&s_actions, 0, sizeof(s_actions));
    if (actions != NULL) {
        s_actions = *actions;
    }

    lv_obj_t *screen = lv_scr_act();
    lv_obj_clean(screen);
    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *header = lv_obj_create(screen);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_size(header, 480, 58);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(COLOR_PANEL), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *brand = create_label(header, "EASYIOT PANEL",
                                   &lv_font_montserrat_20, COLOR_BRAND);
    lv_obj_align(brand, LV_ALIGN_LEFT_MID, 2, 0);

    s_status_badge = create_label(header, "OFFLINE",
                                  &lv_font_montserrat_14, COLOR_MUTED);
    lv_obj_set_style_border_width(s_status_badge, 1, 0);
    lv_obj_set_style_border_color(s_status_badge, lv_color_hex(COLOR_MUTED), 0);
    lv_obj_set_style_radius(s_status_badge, 10, 0);
    lv_obj_set_style_pad_hor(s_status_badge, 8, 0);
    lv_obj_set_style_pad_ver(s_status_badge, 4, 0);
    lv_obj_align(s_status_badge, LV_ALIGN_RIGHT_MID, -2, 0);

    lv_obj_t *section = create_label(screen, "WI-FI SETUP",
                                     &lv_font_montserrat_14, COLOR_MUTED);
    lv_obj_set_style_text_letter_space(section, 2, 0);
    lv_obj_set_pos(section, 22, 73);

    s_network_dropdown = lv_dropdown_create(screen);
    lv_obj_set_pos(s_network_dropdown, 22, 99);
    lv_obj_set_size(s_network_dropdown, 330, 46);
    lv_dropdown_set_options(s_network_dropdown, "No scan results");
    lv_obj_set_style_bg_color(s_network_dropdown, lv_color_hex(COLOR_PANEL), 0);
    lv_obj_set_style_text_color(s_network_dropdown, lv_color_hex(COLOR_TEXT), 0);
    lv_obj_set_style_radius(s_network_dropdown, 8, 0);
    set_border(s_network_dropdown, COLOR_LINE);
    lv_obj_add_event_cb(s_network_dropdown, dropdown_event,
                        LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *scan_button = lv_btn_create(screen);
    lv_obj_set_pos(scan_button, 362, 99);
    lv_obj_set_size(scan_button, 96, 46);
    style_button(scan_button, COLOR_INFO);
    lv_obj_add_event_cb(scan_button, scan_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *scan_label = create_label(scan_button, "SCAN",
                                        &lv_font_montserrat_14, COLOR_INFO);
    lv_obj_center(scan_label);

    s_ssid_input = create_input(screen, "Network name (SSID)", 156);
    lv_textarea_set_max_length(s_ssid_input, PANEL_WIFI_SSID_MAX_LEN);

    s_password_input = create_input(screen, "Wi-Fi password", 215);
    lv_textarea_set_password_mode(s_password_input, true);
    lv_textarea_set_password_show_time(s_password_input, 700);

    s_status_detail = create_label(screen, "Starting Wi-Fi",
                                   &lv_font_montserrat_14, COLOR_WARNING);
    lv_obj_set_width(s_status_detail, 436);
    lv_obj_set_style_text_align(s_status_detail, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_status_detail, 22, 277);

    s_connect_button = lv_btn_create(screen);
    lv_obj_set_pos(s_connect_button, 22, 315);
    lv_obj_set_size(s_connect_button, 292, 58);
    style_button(s_connect_button, COLOR_BRAND);
    lv_obj_add_event_cb(s_connect_button, connect_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *connect_label = create_label(s_connect_button, "CONNECT",
                                           &lv_font_montserrat_20, COLOR_BRAND);
    lv_obj_center(connect_label);

    s_forget_button = lv_btn_create(screen);
    lv_obj_set_pos(s_forget_button, 324, 315);
    lv_obj_set_size(s_forget_button, 134, 58);
    style_button(s_forget_button, COLOR_ERROR);
    lv_obj_add_event_cb(s_forget_button, forget_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *forget_label = create_label(s_forget_button, "FORGET",
                                          &lv_font_montserrat_14, COLOR_ERROR);
    lv_obj_center(forget_label);
    lv_obj_add_flag(s_forget_button, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *note = create_label(
        screen, "Local only - credentials are never shown in logs",
        &lv_font_montserrat_14, COLOR_MUTED);
    lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -18);

    s_keyboard = lv_keyboard_create(screen);
    // The LVGL keyboard constructor is bottom-aligned. Preserve that anchor;
    // set_pos() would be interpreted as an offset and move it off-screen.
    lv_obj_set_size(s_keyboard, 480, 212);
    lv_obj_align(s_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(s_keyboard, lv_color_hex(COLOR_PANEL), 0);
    lv_obj_set_style_bg_opa(s_keyboard, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_keyboard, lv_color_hex(COLOR_PANEL_RAISED),
                              LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(s_keyboard, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_text_color(s_keyboard, lv_color_hex(COLOR_TEXT),
                                LV_PART_ITEMS);
    lv_obj_set_style_border_color(s_keyboard, lv_color_hex(COLOR_LINE),
                                  LV_PART_ITEMS);
    lv_obj_set_style_border_width(s_keyboard, 1, LV_PART_ITEMS);
    lv_keyboard_set_mode(s_keyboard, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(s_keyboard, s_password_input);
    lv_keyboard_set_popovers(s_keyboard, true);
    lv_obj_add_event_cb(s_keyboard, keyboard_event, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(s_keyboard, keyboard_event, LV_EVENT_CANCEL, NULL);
}

void panel_ui_apply_wifi_event(const panel_wifi_event_t *event)
{
    if (event == NULL || s_status_badge == NULL) {
        return;
    }

    update_status(event->state, event->detail);
    if (event->access_point_count == 0) {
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
