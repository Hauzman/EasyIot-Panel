#include "panel_navigation_view.h"

#include "panel_theme.h"
#include "panel_ui_widgets.h"

enum {
    SCREEN_WIDTH = 480,
    SCREEN_HEIGHT = 480,
    DRAWER_WIDTH = 280,
    DRAWER_MARGIN = 14,
    BUTTON_WIDTH = DRAWER_WIDTH - (DRAWER_MARGIN * 2),
    BUTTON_HEIGHT = 50,
};

// Compact line icons share a 20-pixel canvas with the same stroke in both themes.
static const lv_point_t home_icon[] = {
    {1, 9}, {10, 1}, {19, 9}, {17, 9}, {17, 18}, {12, 18},
    {12, 12}, {8, 12}, {8, 18}, {3, 18}, {3, 9}, {1, 9},
};
static const lv_point_t boards_icon[] = {
    {4, 14}, {1, 14}, {1, 1}, {14, 1}, {14, 4},
    {18, 4}, {18, 18}, {4, 18}, {4, 4}, {14, 4},
};
static const lv_point_t add_icon[] = {
    {10, 2}, {10, 18}, {10, 10}, {2, 10}, {18, 10},
};
static const lv_point_t arrange_icon[] = {
    {1, 7}, {5, 3}, {9, 7}, {5, 3}, {5, 17},
    {5, 10}, {15, 10}, {15, 3}, {15, 17}, {11, 13}, {15, 17}, {19, 13},
};
static const lv_point_t settings_icon[] = {
    {8, 1}, {12, 1}, {13, 4}, {16, 3}, {18, 6}, {16, 9},
    {16, 11}, {18, 14}, {16, 17}, {13, 16}, {12, 19}, {8, 19},
    {7, 16}, {4, 17}, {2, 14}, {4, 11}, {4, 9}, {2, 6},
    {4, 3}, {7, 4}, {8, 1},
};

#define ICON_POINTS(points) points, (sizeof(points) / sizeof((points)[0]))

static void navigation_button(lv_obj_t *drawer, lv_coord_t y,
                              const char *text, const lv_point_t *points,
                              uint16_t point_count,
                              bool active, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(drawer);
    lv_obj_set_pos(button, DRAWER_MARGIN, y);
    lv_obj_set_size(button, BUTTON_WIDTH, BUTTON_HEIGHT);
    panel_theme_style_surface(button, false);
    lv_obj_set_style_radius(button, 0, 0);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(button, panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_bg_color(button, panel_theme_color(PANEL_COLOR_BACKGROUND), 0);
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

    lv_obj_t *icon = lv_line_create(button);
    lv_line_set_points(icon, points, point_count);
    lv_obj_set_size(icon, 21, 21);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_set_style_line_color(icon, panel_theme_color(PANEL_COLOR_BRAND), 0);
    lv_obj_set_style_line_width(icon, 2, 0);
    lv_obj_set_style_line_rounded(icon, true, 0);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *value = panel_widget_label(
        button, text, panel_theme_font_body(),
        active ? PANEL_COLOR_BRAND : PANEL_COLOR_TEXT);
    lv_obj_align(value, LV_ALIGN_LEFT_MID, 35, 0);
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
    panel_theme_style_surface(drawer, false);
    lv_obj_set_style_bg_color(drawer,
                               panel_theme_color(PANEL_COLOR_BACKGROUND), 0);
    lv_obj_set_style_radius(drawer, 0, 0);
    lv_obj_set_style_border_side(drawer, LV_BORDER_SIDE_RIGHT, 0);
    lv_obj_set_style_pad_all(drawer, 0, 0);
    lv_obj_clear_flag(drawer,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_EVENT_BUBBLE);

    panel_widget_brand_logo(drawer, 18, 15);

    lv_obj_t *close = lv_btn_create(drawer);
    lv_obj_set_pos(close, DRAWER_WIDTH - DRAWER_MARGIN - 32, 13);
    lv_obj_set_size(close, 32, 32);
    lv_obj_set_ext_click_area(close, 9);
    lv_obj_set_style_pad_all(close, 0, 0);
    lv_obj_set_style_bg_color(close, panel_theme_color(PANEL_COLOR_SUNK), 0);
    lv_obj_set_style_bg_opa(close, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(close, 0, 0);
    lv_obj_set_style_shadow_width(close, 0, 0);
    lv_obj_set_style_radius(close, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(close,
                              panel_theme_color(PANEL_COLOR_SUNK),
                              LV_STATE_PRESSED);
    lv_obj_clear_flag(close, LV_OBJ_FLAG_EVENT_BUBBLE);
    if (callbacks->close)
        lv_obj_add_event_cb(close, callbacks->close, LV_EVENT_CLICKED, NULL);
    lv_obj_t *close_icon = panel_widget_label(
        close, LV_SYMBOL_CLOSE, panel_theme_font_body(),
        PANEL_COLOR_MUTED);
    lv_obj_center(close_icon);

    lv_obj_t *divider = lv_obj_create(drawer);
    lv_obj_set_pos(divider, DRAWER_MARGIN, 58);
    lv_obj_set_size(divider, BUTTON_WIDTH, 1);
    lv_obj_set_style_bg_color(divider,
                              panel_theme_color(PANEL_COLOR_BRAND), 0);
    lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(divider, 0, 0);
    lv_obj_clear_flag(divider,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    navigation_button(drawer, 60, "Home", ICON_POINTS(home_icon), true,
                      callbacks->dashboard);
    navigation_button(drawer, 110, "My boards", ICON_POINTS(boards_icon),
                      false, callbacks->my_boards);
    navigation_button(drawer, 160, "Add board", ICON_POINTS(add_icon), false,
                      callbacks->add_board);
    navigation_button(drawer, 210, "Arrange controls", ICON_POINTS(arrange_icon), false,
                      callbacks->arrange_controls);
    navigation_button(drawer, 260, "Settings", ICON_POINTS(settings_icon), false,
                      callbacks->settings);

    lv_obj_move_foreground(overlay);
    return overlay;
}
