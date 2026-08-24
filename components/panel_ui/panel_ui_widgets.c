#include "panel_ui_widgets.h"

#include "onofre_logo.h"
#include "panel_theme.h"

enum {
    SCREEN_WIDTH = 480,
    HEADER_HEIGHT = 58,
    PAGE_MARGIN = 16,
    PAGE_WIDTH = SCREEN_WIDTH - (PAGE_MARGIN * 2),
};

lv_obj_t *panel_widget_label(lv_obj_t *parent, const char *text,
                             const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text ? text : "");
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

void panel_widget_style_button(lv_obj_t *button, uint32_t color)
{
    panel_theme_style_button(button, (panel_color_t)color, false);
}

static lv_obj_t *icon_button(lv_obj_t *parent, lv_coord_t x,
                             const char *symbol, uint32_t color,
                             lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_pos(button, x, 6);
    lv_obj_set_size(button, 46, 46);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_radius(button, 8, 0);
    lv_obj_set_style_bg_color(
        button, lv_color_hex(PANEL_COLOR_SURFACE_RAISED), LV_STATE_PRESSED);
    if (callback) lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *icon = panel_widget_label(button, symbol,
                                        panel_theme_font_title(), color);
    lv_obj_center(icon);
    return button;
}

lv_obj_t *panel_widget_header(lv_obj_t *screen, bool show_back,
                              lv_event_cb_t back_callback,
                              const char *status, uint32_t status_color,
                              const char *action_symbol,
                              lv_event_cb_t action_callback,
                              lv_obj_t **status_badge)
{
    lv_obj_t *header = lv_obj_create(screen);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_size(header, SCREEN_WIDTH, HEADER_HEIGHT);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(PANEL_COLOR_SURFACE), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(header, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(header, lv_color_hex(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    if (show_back)
        icon_button(header, 2, LV_SYMBOL_LEFT, PANEL_COLOR_MUTED,
                    back_callback);
    lv_obj_t *brand = lv_img_create(header);
    lv_img_set_src(brand, &onofre_logo);
    lv_obj_set_pos(brand, show_back ? 50 : 12, 9);

    const bool has_action = action_symbol && action_symbol[0];
    if (has_action)
        icon_button(header, 430, action_symbol, PANEL_COLOR_MUTED,
                    action_callback);
    lv_obj_t *badge = panel_widget_label(
        header, status ? status : "OFFLINE", panel_theme_font_caption(),
        status_color);
    panel_theme_style_badge(badge, (panel_color_t)status_color);
    lv_obj_align(badge, LV_ALIGN_RIGHT_MID, has_action ? -54 : -10, 0);
    if (status_badge) *status_badge = badge;
    return header;
}

lv_obj_t *panel_widget_page_heading(lv_obj_t *screen, const char *title,
                                    const char *subtitle)
{
    lv_obj_t *heading = panel_widget_label(
        screen, title, panel_theme_font_label(), PANEL_COLOR_MUTED);
    lv_obj_set_style_text_letter_space(heading, 2, 0);
    lv_obj_set_pos(heading, PAGE_MARGIN, 70);
    if (subtitle && subtitle[0]) {
        lv_obj_t *detail = panel_widget_label(
            screen, subtitle, panel_theme_font_caption(), PANEL_COLOR_MUTED);
        lv_obj_set_pos(detail, PAGE_MARGIN, 91);
        lv_obj_set_width(detail, PAGE_WIDTH);
        lv_label_set_long_mode(detail, LV_LABEL_LONG_DOT);
    }
    return heading;
}
