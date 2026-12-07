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

static void field_label(lv_obj_t *screen, const char *text, lv_coord_t y)
{
    lv_obj_t *label = panel_widget_label(
        screen, text, panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(label, 22, y);
    lv_obj_set_style_text_letter_space(label, 1, 0);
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
    lv_event_cb_t address_mode_callback, panel_device_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "MANUAL",
                        PANEL_COLOR_INFO, false, NULL, NULL,
                        &handles->status_badge);
    panel_widget_page_heading(
        screen, LV_SYMBOL_PLUS "  ADD DEVICE",
        "Use this when local discovery cannot find the board");
    field_label(screen, "HOSTNAME OR IPV4", 116);
    handles->host = input(screen, "Device address", 136,
                          EASYIOT_SESSION_HOST_MAX, input_callback);
    lv_obj_set_width(handles->host, 334);
    lv_obj_t *address_mode = lv_btn_create(screen);
    lv_obj_set_pos(address_mode, 372, 136);
    lv_obj_set_size(address_mode, 86, 48);
    panel_widget_style_button(address_mode, PANEL_COLOR_INFO);
    lv_obj_t *mode_label = panel_widget_label(
        address_mode, "ABC", panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_center(mode_label);
    lv_obj_add_event_cb(address_mode, address_mode_callback, LV_EVENT_CLICKED,
                        mode_label);

    field_label(screen, "HTTP PORT", 194);
    handles->port = input(screen, "Port", 214, 5, input_callback);
    lv_textarea_set_accepted_chars(handles->port, "0123456789");
    lv_textarea_set_text(handles->port, "80");
    handles->status = panel_widget_label(
        screen, "Authenticated configuration verifies device identity",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 278);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);
    handles->connect = lv_btn_create(screen);
    lv_obj_set_pos(handles->connect, PAGE_MARGIN, 314);
    lv_obj_set_size(handles->connect, PAGE_WIDTH, 58);
    panel_widget_style_primary_button(handles->connect);
    lv_obj_add_event_cb(handles->connect, continue_callback, LV_EVENT_CLICKED,
                        NULL);
    lv_obj_t *label = panel_widget_label(
        handles->connect, "CONTINUE", panel_theme_font_body(),
        PANEL_COLOR_BACKGROUND);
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
                        PANEL_COLOR_HEALTHY, false, NULL, NULL,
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

    field_label(screen, "LOCAL DEVICE USERNAME", 124);
    handles->username = input(screen, "Username", 144,
                              EASYIOT_SESSION_USERNAME_MAX, input_callback);
    field_label(screen, "LOCAL DEVICE PASSWORD", 202);
    handles->password = input(screen, "Password", 218,
                              EASYIOT_SESSION_PASSWORD_MAX, input_callback);
    lv_textarea_set_password_mode(handles->password, true);
    lv_textarea_set_password_show_time(handles->password, 700);
    handles->status = panel_widget_label(
        screen, "Credentials optional on debug firmware",
        &lv_font_montserrat_14, PANEL_COLOR_INFO);
    lv_obj_set_pos(handles->status, 22, 278);
    lv_obj_set_width(handles->status, 436);
    lv_obj_set_style_text_align(handles->status, LV_TEXT_ALIGN_CENTER, 0);

    handles->connect = lv_btn_create(screen);
    lv_obj_set_pos(handles->connect, PAGE_MARGIN, 314);
    lv_obj_set_size(handles->connect, PAGE_WIDTH, 58);
    panel_widget_style_primary_button(handles->connect);
    lv_obj_add_event_cb(handles->connect, login_callback, LV_EVENT_CLICKED,
                        NULL);
    lv_obj_t *login = panel_widget_label(
        handles->connect, "CONNECT", &lv_font_montserrat_20,
        PANEL_COLOR_BACKGROUND);
    lv_obj_center(login);
    panel_widget_footer_hint(
        screen, "Local board login - not the Onofre mobile account");
    handles->keyboard = keyboard(screen, handles->username,
                                 keyboard_callback);
}
