#include "panel_device_setup_view.h"

#include <stdio.h>

#include "easyiot_session.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { SCREEN_WIDTH = 480, PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

static lv_obj_t *input(lv_obj_t *screen, const char *placeholder,
                       lv_coord_t y, size_t max_length,
                       lv_event_cb_t input_callback)
{
    lv_obj_t *value = lv_textarea_create(screen);
    lv_obj_set_pos(value, 22, y);
    lv_obj_set_size(value, 436, 48);
    lv_textarea_set_one_line(value, true);
    lv_textarea_set_max_length(value, max_length);
    lv_textarea_set_placeholder_text(value, placeholder);
    panel_theme_style_field(value);
    lv_obj_add_flag(value,
                    LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_set_ext_click_area(value, 8);
    lv_obj_add_event_cb(value, input_callback, LV_EVENT_PRESSED, NULL);
    return value;
}

static lv_obj_t *keyboard(lv_obj_t *screen, lv_obj_t *textarea,
                          lv_event_cb_t callback)
{
    lv_obj_t *value = lv_keyboard_create(screen);
    lv_obj_set_size(value, SCREEN_WIDTH, 212);
    lv_obj_align(value, LV_ALIGN_BOTTOM_MID, 0, 0);
    panel_theme_style_keyboard(value);
    lv_keyboard_set_mode(value, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(value, textarea);
    lv_keyboard_set_popovers(value, true);
    lv_obj_add_event_cb(value, callback, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(value, callback, LV_EVENT_CANCEL, NULL);
    lv_obj_add_flag(value, LV_OBJ_FLAG_HIDDEN);
    return value;
}

void panel_device_setup_view_create_manual(
    lv_event_cb_t back_callback, lv_event_cb_t continue_callback,
    lv_event_cb_t input_callback, lv_event_cb_t keyboard_callback,
    panel_device_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "MANUAL",
                        PANEL_COLOR_INFO, NULL, NULL,
                        &handles->status_badge);
    panel_widget_page_heading(
        screen, "ADD DEVICE",
        "Use this when local discovery cannot find the board");
    handles->host = input(screen, "Hostname or IPv4 address", 126,
                          EASYIOT_SESSION_HOST_MAX, input_callback);
    handles->port = input(screen, "HTTP port", 184, 5, input_callback);
    lv_textarea_set_text(handles->port, "80");
    handles->status = panel_widget_label(
        screen, "Authenticated configuration verifies device identity",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 250);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);
    handles->connect = lv_btn_create(screen);
    lv_obj_set_pos(handles->connect, PAGE_MARGIN, 292);
    lv_obj_set_size(handles->connect, PAGE_WIDTH, 58);
    panel_widget_style_button(handles->connect, PANEL_COLOR_BRAND);
    lv_obj_add_event_cb(handles->connect, continue_callback, LV_EVENT_CLICKED,
                        NULL);
    lv_obj_t *label = panel_widget_label(
        handles->connect, "CONTINUE", panel_theme_font_body(),
        PANEL_COLOR_BRAND);
    lv_obj_center(label);
    handles->keyboard = keyboard(screen, handles->host, keyboard_callback);
}

void panel_device_setup_view_create_login(
    const easyiot_discovered_device_t *device, lv_event_cb_t back_callback,
    lv_event_cb_t login_callback, lv_event_cb_t input_callback,
    lv_event_cb_t keyboard_callback, panel_device_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "LOCAL",
                        PANEL_COLOR_HEALTHY, NULL, NULL,
                        &handles->status_badge);
    lv_obj_t *name = panel_widget_label(screen, device->instance,
                                        &lv_font_montserrat_20,
                                        PANEL_COLOR_TEXT);
    lv_obj_set_pos(name, PAGE_MARGIN, 72);
    lv_obj_set_width(name, 436);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    char endpoint[96];
    if (device->ipv4[0])
        snprintf(endpoint, sizeof(endpoint), "IP %s  |  %s:%u", device->ipv4,
                 device->hostname, (unsigned)device->port);
    else
        snprintf(endpoint, sizeof(endpoint), "%s:%u", device->hostname,
                 (unsigned)device->port);
    lv_obj_t *endpoint_label = panel_widget_label(
        screen, endpoint, &lv_font_montserrat_14, PANEL_COLOR_MUTED);
    lv_obj_set_pos(endpoint_label, PAGE_MARGIN, 101);
    lv_obj_set_width(endpoint_label, 436);
    lv_label_set_long_mode(endpoint_label, LV_LABEL_LONG_DOT);

    handles->username = input(screen, "Local device username", 133,
                              EASYIOT_SESSION_USERNAME_MAX, input_callback);
    handles->password = input(screen, "Local device password", 191,
                              EASYIOT_SESSION_PASSWORD_MAX, input_callback);
    lv_textarea_set_password_mode(handles->password, true);
    lv_textarea_set_password_show_time(handles->password, 700);
    handles->status = panel_widget_label(
        screen, "Credentials optional on debug firmware",
        &lv_font_montserrat_14, PANEL_COLOR_INFO);
    lv_obj_set_pos(handles->status, 22, 257);
    lv_obj_set_width(handles->status, 436);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);

    handles->connect = lv_btn_create(screen);
    lv_obj_set_pos(handles->connect, PAGE_MARGIN, 296);
    lv_obj_set_size(handles->connect, PAGE_WIDTH, 58);
    panel_widget_style_button(handles->connect, PANEL_COLOR_BRAND);
    lv_obj_add_event_cb(handles->connect, login_callback, LV_EVENT_CLICKED,
                        NULL);
    lv_obj_t *login = panel_widget_label(
        handles->connect, "CONNECT", &lv_font_montserrat_20,
        PANEL_COLOR_BRAND);
    lv_obj_center(login);
    lv_obj_t *note = panel_widget_label(
        screen, "Local board login, not the Onofre mobile account",
        &lv_font_montserrat_14, PANEL_COLOR_MUTED);
    lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -18);
    handles->keyboard = keyboard(screen, handles->username,
                                 keyboard_callback);
}
