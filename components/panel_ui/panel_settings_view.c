#include "panel_settings_view.h"

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    PAGE_MARGIN = 16,
    PAGE_WIDTH = 448,
};

static lv_obj_t *create_row(lv_obj_t *screen, lv_coord_t y,
                            const char *symbol, const char *title,
                            const char *detail, lv_event_cb_t callback)
{
    lv_obj_t *row = lv_obj_create(screen);
    lv_obj_set_pos(row, PAGE_MARGIN, y);
    lv_obj_set_size(row, PAGE_WIDTH, 66);
    panel_theme_style_surface(row, false);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    panel_widget_icon_plate(
        row, symbol, callback ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED,
        2, 8, 36);
    lv_obj_t *name = panel_widget_label(
        row, title, panel_theme_font_body(), PANEL_COLOR_TEXT);
    lv_obj_set_pos(name, 52, 7);
    lv_obj_t *metadata = panel_widget_label(
        row, detail, &lv_font_montserrat_14, PANEL_COLOR_MUTED);
    lv_obj_set_pos(metadata, 52, 33);
    lv_obj_set_width(metadata, 330);
    lv_label_set_long_mode(metadata, LV_LABEL_LONG_DOT);

    if (callback) {
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(
            row, lv_color_hex(PANEL_COLOR_SURFACE_RAISED), LV_STATE_PRESSED);
        lv_obj_add_event_cb(row, callback, LV_EVENT_CLICKED, NULL);
        lv_obj_t *arrow = panel_widget_label(
            row, LV_SYMBOL_RIGHT, &lv_font_montserrat_20, PANEL_COLOR_BRAND);
        lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -4, 0);
    }
    return row;
}

void panel_settings_view_create(bool wifi_online,
                                lv_event_cb_t back_callback,
                                lv_event_cb_t devices_callback,
                                lv_event_cb_t wifi_callback,
                                lv_event_cb_t diagnostics_callback)
{
    lv_obj_t *screen = lv_scr_act();
    panel_theme_apply_screen(screen);
    panel_widget_header(screen, true, back_callback, LV_SYMBOL_WIFI,
                        wifi_online ? PANEL_COLOR_HEALTHY
                                    : PANEL_COLOR_WARNING,
                        false, NULL, NULL, NULL);

    panel_widget_section_heading(screen, "CONNECTIVITY", 72);
    create_row(screen, 104, LV_SYMBOL_DIRECTORY, "Devices",
               "Discover and connect local EasyIot boards",
               devices_callback);
    create_row(screen, 178, LV_SYMBOL_WIFI, "Wi-Fi",
               "Scan, reconnect, or forget this panel network",
               wifi_callback);

    panel_widget_section_heading(screen, "PANEL", 262);
    create_row(screen, 294, LV_SYMBOL_EYE_OPEN, "Appearance",
               "Dark theme  |  light theme planned", NULL);
    create_row(screen, 368, LV_SYMBOL_SETTINGS, "Diagnostics",
               "Version, memory, sessions, and local status",
               diagnostics_callback);
}
