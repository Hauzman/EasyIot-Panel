#include "panel_wifi_setup_view.h"

#include <stdio.h>

#include "esp_app_desc.h"
#include "panel_storage.h"
#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum { PAGE_MARGIN = 16, PAGE_WIDTH = 448 };

static lv_obj_t *label(lv_obj_t *parent, const char *text,
                       const lv_font_t *font, panel_color_t color)
{
    return panel_widget_label(parent, text, font, color);
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, lv_coord_t y,
                        panel_color_t color, lv_event_cb_t callback)
{
    lv_obj_t *value = lv_btn_create(parent);
    lv_obj_set_pos(value, PAGE_MARGIN, y);
    lv_obj_set_size(value, PAGE_WIDTH, 58);
    panel_widget_style_button(value, color);
    lv_obj_add_event_cb(value, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *caption = label(value, text, panel_theme_font_body(), color);
    lv_obj_center(caption);
    return value;
}

static lv_obj_t *primary_button(lv_obj_t *parent, const char *text,
                                lv_coord_t y, lv_event_cb_t callback)
{
    lv_obj_t *value = lv_btn_create(parent);
    lv_obj_set_pos(value, PAGE_MARGIN, y);
    lv_obj_set_size(value, PAGE_WIDTH, 58);
    panel_widget_style_primary_button(value);
    lv_obj_add_event_cb(value, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *caption = label(value, text, panel_theme_font_body(),
                              PANEL_COLOR_BACKGROUND);
    lv_obj_center(caption);
    return value;
}

static void header(lv_obj_t *screen, bool show_back,
                   lv_event_cb_t back_callback,
                   panel_wifi_setup_handles_t *handles)
{
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, show_back, back_callback, "WI-FI",
                        PANEL_COLOR_INFO, false, NULL, NULL,
                        &handles->status_badge);
}

static lv_obj_t *status(lv_obj_t *screen, const char *text, lv_coord_t y)
{
    lv_obj_t *value = label(screen, text, panel_theme_font_caption(),
                            PANEL_COLOR_MUTED);
    lv_obj_set_pos(value, 22, y);
    lv_obj_set_width(value, 436);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_CENTER, 0);
    return value;
}

void panel_wifi_setup_view_create_methods(
    bool show_back, bool portal_active, const char *portal_ssid,
    const char *portal_code, lv_event_cb_t back_callback,
    lv_event_cb_t scan_callback, lv_event_cb_t manual_callback,
    lv_event_cb_t forget_callback,
    panel_wifi_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    header(screen, show_back, back_callback, handles);
    panel_widget_page_heading(screen, "Wi-Fi setup", NULL);
    primary_button(screen, LV_SYMBOL_WIFI "  Scan networks", 118, scan_callback);
    button(screen, LV_SYMBOL_EDIT "  Enter manually", 188,
           PANEL_COLOR_INFO, manual_callback);
    handles->forget = button(screen, LV_SYMBOL_TRASH "  Forget this network",
                             258, PANEL_COLOR_ERROR, forget_callback);
    handles->status = status(screen,
        "Saved credentials reconnect automatically after startup", 338);
    lv_obj_t *phone_network = status(screen, "", 370);
    lv_obj_t *phone_code = status(screen, "", 398);
    if (portal_active && portal_ssid && portal_ssid[0] &&
        portal_code && portal_code[0]) {
        char network_text[64];
        char code_text[40];
        snprintf(network_text, sizeof(network_text), "PHONE WI-FI  %s",
                 portal_ssid);
        snprintf(code_text, sizeof(code_text), "SETUP CODE  %s", portal_code);
        lv_label_set_text(phone_network, network_text);
        lv_label_set_text(phone_code, code_text);
        lv_obj_set_style_text_color(phone_network,
                                    panel_theme_color(PANEL_COLOR_INFO), 0);
        lv_obj_set_style_text_color(phone_code,
                                    panel_theme_color(PANEL_COLOR_BRAND), 0);
    } else {
        lv_obj_add_flag(phone_network, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(phone_code, LV_OBJ_FLAG_HIDDEN);
    }
    char version_text[48];
    snprintf(version_text, sizeof(version_text), "FW v%s",
             esp_app_get_description()->version);
    status(screen, version_text, 426);
}

void panel_wifi_setup_view_create_scan(
    lv_event_cb_t back_callback, lv_event_cb_t rescan_callback,
    lv_event_cb_t select_callback, lv_event_cb_t dropdown_callback,
    panel_wifi_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    header(screen, true, back_callback, handles);
    panel_widget_page_heading(screen, "Available networks", NULL);
    handles->network_dropdown = lv_dropdown_create(screen);
    lv_obj_set_pos(handles->network_dropdown, PAGE_MARGIN, 132);
    lv_obj_set_size(handles->network_dropdown, 322, 54);
    lv_dropdown_set_options(handles->network_dropdown, "Scanning...");
    panel_theme_style_picker(handles->network_dropdown);
    lv_obj_add_event_cb(handles->network_dropdown, dropdown_callback,
                        LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *rescan = lv_btn_create(screen);
    lv_obj_set_pos(rescan, 350, 132);
    lv_obj_set_size(rescan, 114, 54);
    panel_widget_style_button(rescan, PANEL_COLOR_INFO);
    lv_obj_add_event_cb(rescan, rescan_callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *rescan_text = label(rescan, "Rescan",
                                  panel_theme_font_caption(), PANEL_COLOR_INFO);
    lv_obj_center(rescan_text);
    handles->status = status(screen, "Searching for networks", 208);
    handles->connect = primary_button(screen, "Use selected network", 250,
                                      select_callback);
    lv_obj_add_state(handles->connect, LV_STATE_DISABLED);
    panel_widget_footer_hint(screen,
        "Hidden networks can be entered through Manual setup");
}

void panel_wifi_setup_view_create_credentials(
    const char *ssid, lv_event_cb_t back_callback,
    lv_event_cb_t connect_callback, lv_event_cb_t input_callback,
    lv_event_cb_t keyboard_callback, panel_wifi_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    header(screen, true, back_callback, handles);
    panel_widget_page_heading(screen, "Connect to Wi-Fi", NULL);
    handles->ssid = panel_widget_entry_field(screen, "Network name", "SSID", 16, 110, 218,
                                             PANEL_WIFI_SSID_MAX_LEN, input_callback);
    if (ssid && ssid[0]) lv_textarea_set_text(handles->ssid, ssid);
    handles->password = panel_widget_entry_field(screen, "Wi-Fi password", "Password", 246, 110, 218,
                                                 PANEL_WIFI_PASSWORD_MAX_LEN, input_callback);
    lv_textarea_set_password_mode(handles->password, true);
    lv_textarea_set_password_show_time(handles->password, 700);
    handles->status = label(screen, "Leave the password empty for an open network.",
                            panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(handles->status, PAGE_MARGIN, 196);
    lv_obj_set_width(handles->status, 294);
    handles->connect = panel_widget_entry_action(screen, "Connect", connect_callback);
    handles->keyboard = panel_widget_entry_keyboard(screen, handles->password, keyboard_callback);
}

void panel_wifi_setup_view_create_progress(
    const char *ssid, lv_event_cb_t change_callback,
    panel_wifi_setup_handles_t *handles)
{
    lv_obj_t *screen = lv_scr_act();
    header(screen, false, NULL, handles);
    panel_widget_page_heading(screen, "Connecting to Wi-Fi", NULL);
    lv_obj_t *network = label(screen, ssid && ssid[0] ? ssid : "Saved network",
                              &lv_font_montserrat_20, PANEL_COLOR_TEXT);
    lv_obj_set_pos(network, 22, 154);
    lv_obj_set_width(network, 436);
    lv_label_set_long_mode(network, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(network, LV_TEXT_ALIGN_CENTER, 0);
    handles->status = status(screen, "Waiting for an IP address", 202);
    handles->connect = button(screen, "Change network", 270,
                              PANEL_COLOR_INFO, change_callback);
    panel_widget_footer_hint(screen,
        "Automatic retry continues until you choose another network");
}
