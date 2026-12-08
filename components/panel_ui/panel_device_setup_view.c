#include "panel_device_setup_view.h"

#include <stdio.h>

#include "easyiot_session.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

void panel_device_setup_view_create_manual(
    lv_event_cb_t back_callback, lv_event_cb_t continue_callback,
    lv_event_cb_t input_callback, lv_event_cb_t keyboard_callback,
    lv_event_cb_t address_mode_callback, panel_device_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, NULL,
                        PANEL_COLOR_INFO, false, NULL, NULL, NULL);
    panel_widget_page_heading(screen, "Add by address", NULL);
    handles->host = panel_widget_entry_field(screen, "Board address", "192.0.2.10", 16, 110, 340,
                          EASYIOT_SESSION_HOST_MAX, input_callback);
    handles->port = panel_widget_entry_field(screen, "HTTP port", "80", 368, 110, 96, 5, input_callback);
    lv_textarea_set_accepted_chars(handles->port, "0123456789");
    lv_textarea_set_text(handles->port, "80");
    lv_obj_t *address_mode = lv_btn_create(screen);
    lv_obj_set_pos(address_mode, 16, 196);
    lv_obj_set_size(address_mode, 130, 50);
    panel_theme_style_surface(address_mode, true);
    handles->mode_label = panel_widget_label(address_mode, "Use letters", panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_center(handles->mode_label);
    lv_obj_add_event_cb(address_mode, address_mode_callback, LV_EVENT_CLICKED, NULL);
    handles->connect = panel_widget_entry_action(screen, "Continue", continue_callback);
    handles->status = panel_widget_label(screen, "", panel_theme_font_caption(), PANEL_COLOR_ERROR);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 248);
    lv_obj_set_width(handles->status, PAGE_WIDTH);
    handles->keyboard = panel_widget_entry_keyboard(screen, handles->host, keyboard_callback);
    static const char *address_keys[] = {
        "1", "2", "3", LV_SYMBOL_BACKSPACE, "\n",
        "4", "5", "6", LV_SYMBOL_LEFT, "\n",
        "7", "8", "9", LV_SYMBOL_RIGHT, "\n",
        ".", "0", LV_SYMBOL_OK, ""
    };
    static const lv_btnmatrix_ctrl_t key_widths[] = {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, LV_BTNMATRIX_CTRL_NO_REPEAT | 2,
    };
    lv_keyboard_set_map(handles->keyboard, LV_KEYBOARD_MODE_USER_1, address_keys, key_widths);
}

void panel_device_setup_view_create_login(
    const easyiot_discovered_device_t *device, lv_event_cb_t back_callback,
    lv_event_cb_t login_callback, lv_event_cb_t input_callback,
    lv_event_cb_t keyboard_callback, panel_device_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, "LOCAL",
                        PANEL_COLOR_INFO, false, NULL, NULL, &handles->status_badge);
    lv_obj_t *icon = panel_widget_board_icon(screen);
    lv_obj_align(icon, LV_ALIGN_TOP_LEFT, 16, 62);
    lv_obj_t *name = panel_widget_label(screen, device->instance,
                                       panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(name, 62, 58);
    lv_obj_set_width(name, 402);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    char endpoint[96];
    const char *address = device->ipv4[0] ? device->ipv4 : device->hostname;
    snprintf(endpoint, sizeof(endpoint), "%s:%u", address, (unsigned)device->port);
    lv_obj_t *endpoint_label = panel_widget_label(screen, endpoint,
                                                 panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(endpoint_label, 62, 84);
    lv_obj_set_width(endpoint_label, 402);
    lv_label_set_long_mode(endpoint_label, LV_LABEL_LONG_DOT);
    handles->username = panel_widget_entry_field(screen, "Board username", "Username", 16, 110, 218,
                              EASYIOT_SESSION_USERNAME_MAX, input_callback);
    handles->password = panel_widget_entry_field(screen, "Board password", "Password", 246, 110, 218,
                              EASYIOT_SESSION_PASSWORD_MAX, input_callback);
    lv_textarea_set_password_mode(handles->password, true);
    lv_textarea_set_password_show_time(handles->password, 700);
    handles->status = panel_widget_label(screen, "Use the login from the board WebUI.",
                                         panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 194);
    lv_obj_set_width(handles->status, 294);
    handles->connect = panel_widget_entry_action(screen, "Connect", login_callback);
    panel_widget_footer_hint(screen, "Leave blank if the board allows access without a login.");
    handles->keyboard = panel_widget_entry_keyboard(screen, handles->username,
                                 keyboard_callback);
}
