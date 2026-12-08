#include "panel_settings_view.h"

#include <stdio.h>

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
    ROW_HEIGHT = 58,
};

static lv_obj_t *create_row(lv_obj_t *screen, lv_coord_t y,
                            const char *symbol, const char *title,
                            const char *detail, lv_event_cb_t callback,
                            lv_obj_t **detail_handle)
{
    lv_obj_t *row = lv_obj_create(screen);
    lv_obj_set_pos(row, PAGE_MARGIN, y);
    lv_obj_set_size(row, PAGE_WIDTH, ROW_HEIGHT);
    panel_theme_style_surface(row, false);
    lv_obj_set_style_radius(row, 0, 0);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    if (symbol)
        panel_widget_icon_plate(
            row, symbol, callback ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED,
            8, 14, 30);
    lv_obj_t *name = panel_widget_label(
        row, title, panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(name, 45, 7);
    lv_obj_t *metadata = panel_widget_label(
        row, detail, &lv_font_montserrat_14, PANEL_COLOR_MUTED);
    lv_obj_set_pos(metadata, 45, 29);
    lv_obj_set_width(metadata, 332);
    lv_label_set_long_mode(metadata, LV_LABEL_LONG_DOT);
    if (detail_handle) *detail_handle = metadata;

    if (callback) {
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(
            row, panel_theme_color(PANEL_COLOR_SURFACE_RAISED), LV_STATE_PRESSED);
        lv_obj_add_event_cb(row, callback, LV_EVENT_CLICKED, NULL);
        lv_obj_t *arrow = panel_widget_label(
            row, LV_SYMBOL_RIGHT, &lv_font_montserrat_20, PANEL_COLOR_BRAND);
        lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -10, 0);
    }
    return row;
}

void panel_settings_view_create(bool wifi_online,
                                panel_color_scheme_t color_scheme,
                                panel_timezone_t timezone,
                                lv_event_cb_t back_callback,
                                lv_event_cb_t devices_callback,
                                lv_event_cb_t wifi_callback,
                                lv_event_cb_t appearance_callback,
                                lv_obj_t **appearance_detail,
                                panel_display_settings_t display,
                                lv_event_cb_t display_callback,
                                lv_event_cb_t time_callback,
                                lv_event_cb_t updates_callback,
                                lv_event_cb_t diagnostics_callback)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, LV_SYMBOL_WIFI,
                        wifi_online ? PANEL_COLOR_HEALTHY
                                    : PANEL_COLOR_WARNING,
                        false, NULL, NULL, NULL);

    lv_obj_t *content = lv_obj_create(screen);
    lv_obj_set_pos(content, 0, 56);
    lv_obj_set_size(content, 480, 424);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 0, 0);
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);

    panel_widget_section_heading(content, "Connectivity", 4);
    lv_obj_t *boards = create_row(content, 32, NULL, "Boards",
                                  "Add boards and manage saved ones",
                                  devices_callback, NULL);
    panel_widget_board_icon(boards);
    create_row(content, 94, LV_SYMBOL_WIFI, "Wi-Fi",
               "Networks and connection settings",
               wifi_callback, NULL);

    panel_widget_section_heading(content, "Panel", 152);
    create_row(content, 180, LV_SYMBOL_EYE_OPEN, "Appearance",
               color_scheme == PANEL_COLOR_SCHEME_LIGHT
                   ? "Light theme  |  tap for dark"
                   : "Dark theme  |  tap for light",
               appearance_callback, appearance_detail);
    char return_time[16] = "Off";
    const unsigned seconds = (unsigned)panel_menu_timeout_seconds(display.menu);
    if (seconds) snprintf(return_time, sizeof(return_time), "%u s", seconds);
    char timers[64];
    snprintf(timers, sizeof(timers), "Screen: %s  |  Return to Home: %s",
             panel_display_timeout_label(display.screen), return_time);
    create_row(content, 240, LV_SYMBOL_HOME, "Display & menus", timers,
               display_callback, NULL);
    create_row(content, 300, LV_SYMBOL_REFRESH, "Time",
               panel_timezone_label(timezone), time_callback, NULL);
    create_row(content, 360, LV_SYMBOL_DOWNLOAD, "Updates",
               "Firmware version and updates",
               updates_callback, NULL);
    create_row(content, 420, LV_SYMBOL_SETTINGS, "Diagnostics",
               "Version, memory, sessions, local status",
               diagnostics_callback, NULL);
}
