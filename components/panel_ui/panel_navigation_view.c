#include "panel_navigation_view.h"

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    SCREEN_WIDTH = 480,
    SCREEN_HEIGHT = 480,
    DRAWER_WIDTH = 320,
    DRAWER_MARGIN = 14,
    BUTTON_WIDTH = DRAWER_WIDTH - (DRAWER_MARGIN * 2),
    BUTTON_HEIGHT = 58,
};

static lv_obj_t *navigation_icon(lv_obj_t *parent, const char *symbol,
                                 panel_color_t color)
{
    lv_obj_t *plate = lv_obj_create(parent);
    lv_obj_set_pos(plate, 8, 10);
    lv_obj_set_size(plate, 38, 38);
    lv_obj_set_style_radius(plate, 9, 0);
    lv_obj_set_style_bg_color(plate,
                              panel_theme_color(PANEL_COLOR_SUNK), 0);
    lv_obj_set_style_bg_opa(plate, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(plate, 1, 0);
    lv_obj_set_style_border_color(plate,
                                  panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_pad_all(plate, 0, 0);
    lv_obj_clear_flag(plate,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *icon = panel_widget_label(
        plate, symbol, &lv_font_montserrat_28, color);
    lv_obj_center(icon);
    return plate;
}

static void navigation_button(lv_obj_t *drawer, lv_coord_t y,
                              const char *text, const char *symbol,
                              bool active, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(drawer);
    lv_obj_set_pos(button, DRAWER_MARGIN, y);
    lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);
    panel_theme_style_surface(button, false);
    lv_obj_set_style_radius(button, 10, 0);
    lv_obj_set_style_border_color(
        button, panel_theme_color(active ? PANEL_COLOR_BRAND
                                         : PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_bg_color(
        button, panel_theme_color(active ? PANEL_COLOR_ON_SURFACE
                                         : PANEL_COLOR_SURFACE), 0);
    lv_obj_set_style_bg_color(button,
                              panel_theme_color(PANEL_COLOR_SUNK),
                              LV_STATE_PRESSED);
    lv_obj_set_style_transform_zoom(button, 250, LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_EVENT_BUBBLE);
    if (callback) {
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    } else {
        lv_obj_add_state(button, LV_STATE_DISABLED);
        lv_obj_set_style_opa(button, LV_OPA_50, LV_STATE_DISABLED);
    }

    navigation_icon(button, symbol,
                    active ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED);
    lv_obj_t *value = panel_widget_label(
        button, text, panel_theme_font_body(),
        active ? PANEL_COLOR_BRAND : PANEL_COLOR_TEXT);
    lv_obj_align(value, LV_ALIGN_LEFT_MID, 56, 0);

    lv_obj_t *chevron = panel_widget_label(
        button, LV_SYMBOL_RIGHT, panel_theme_font_label(),
        active ? PANEL_COLOR_BRAND : PANEL_COLOR_MUTED);
    lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -12, 0);

    if (active) {
        lv_obj_t *marker = lv_obj_create(button);
        lv_obj_set_pos(marker, 0, 11);
        lv_obj_set_size(marker, 3, 36);
        lv_obj_set_style_radius(marker, 2, 0);
        lv_obj_set_style_bg_color(marker,
                                  panel_theme_color(PANEL_COLOR_BRAND), 0);
        lv_obj_set_style_bg_opa(marker, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(marker, 0, 0);
        lv_obj_clear_flag(marker,
                          LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    }
}

lv_obj_t *panel_navigation_view_create(
    lv_obj_t *screen, const panel_navigation_callbacks_t *callbacks)
{
    if (!screen || !callbacks) return NULL;

    lv_obj_t *overlay = lv_obj_create(screen);
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_size(overlay, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_obj_set_style_radius(overlay, 0, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_60, 0);
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_CLICKABLE);
    if (callbacks->close)
        lv_obj_add_event_cb(overlay, callbacks->close, LV_EVENT_CLICKED, NULL);

    lv_obj_t *drawer = lv_obj_create(overlay);
    lv_obj_set_pos(drawer, 0, 0);
    lv_obj_set_size(drawer, DRAWER_WIDTH, SCREEN_HEIGHT);
    panel_theme_style_surface(drawer, true);
    lv_obj_set_style_radius(drawer, 0, 0);
    lv_obj_set_style_border_side(drawer, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_pad_all(drawer, 0, 0);
    lv_obj_clear_flag(drawer,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_EVENT_BUBBLE);

    panel_widget_brand_logo(drawer, 18, 15);

    lv_obj_t *close = lv_btn_create(drawer);
    lv_obj_set_pos(close, 264, 4);
    lv_obj_set_size(close, 50, 50);
    lv_obj_set_style_bg_opa(close, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(close, 0, 0);
    lv_obj_set_style_shadow_width(close, 0, 0);
    lv_obj_set_style_radius(close, 8, 0);
    lv_obj_set_style_bg_color(close,
                              panel_theme_color(PANEL_COLOR_SUNK),
                              LV_STATE_PRESSED);
    lv_obj_clear_flag(close, LV_OBJ_FLAG_EVENT_BUBBLE);
    if (callbacks->close)
        lv_obj_add_event_cb(close, callbacks->close, LV_EVENT_CLICKED, NULL);
    lv_obj_t *close_icon = panel_widget_label(
        close, LV_SYMBOL_CLOSE, &lv_font_montserrat_28,
        PANEL_COLOR_MUTED);
    lv_obj_center(close_icon);

    lv_obj_t *divider = lv_obj_create(drawer);
    lv_obj_set_pos(divider, 14, 64);
    lv_obj_set_size(divider, BUTTON_WIDTH, 1);
    lv_obj_set_style_bg_color(divider,
                              panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(divider, 0, 0);
    lv_obj_clear_flag(divider,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *section = panel_widget_label(
        drawer, "NAVIGATION", panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_style_text_letter_space(section, 2, 0);
    lv_obj_set_pos(section, 18, 72);

    navigation_button(drawer, 92, "Dashboard", LV_SYMBOL_HOME, true,
                      callbacks->dashboard);
    navigation_button(drawer, 156, "Arrange controls", LV_SYMBOL_LIST, false,
                      callbacks->arrange_controls);
    navigation_button(drawer, 220, "Add board", LV_SYMBOL_PLUS, false,
                      callbacks->add_board);
    navigation_button(drawer, 284, "My boards", LV_SYMBOL_DIRECTORY,
                      false, callbacks->my_boards);
    navigation_button(drawer, 348, "Settings", LV_SYMBOL_SETTINGS, false,
                      callbacks->settings);

    lv_obj_t *hint = panel_widget_label(
        drawer, "Wi-Fi  •  Time  •  Diagnostics",
        panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(hint, 18, 452);
    lv_obj_set_width(hint, DRAWER_WIDTH - 40);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_DOT);

    lv_obj_move_foreground(overlay);
    return overlay;
}
