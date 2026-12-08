#include "panel_ui_widgets.h"

#include <string.h>
#include <time.h>

#include "onofre_logo.h"
#include "panel_clock.h"
#include "panel_theme.h"
#include "panel_feature_visual.h"

enum {
    SCREEN_WIDTH = 480,
    HEADER_HEIGHT = 52,
    HEADER_ICON_Y_OFFSET = -12,
    PAGE_MARGIN = 16,
    PAGE_WIDTH = SCREEN_WIDTH - (PAGE_MARGIN * 2),
};

lv_obj_t *panel_widget_label(lv_obj_t *parent, const char *text,
                             const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text ? text : "");
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, panel_theme_color(color), 0);
    return label;
}

static void refresh_clock(lv_timer_t *timer)
{
    lv_obj_t *label = timer->user_data;
    char text[PANEL_CLOCK_TEXT_SIZE];
    panel_clock_format(time(NULL), text);
    if (strcmp(lv_label_get_text(label), text) != 0)
        lv_label_set_text(label, text);
}

static void delete_clock_timer(lv_event_t *event)
{
    lv_timer_del(lv_event_get_user_data(event));
}

lv_obj_t *panel_widget_clock(lv_obj_t *parent, const lv_font_t *font)
{
    char text[PANEL_CLOCK_TEXT_SIZE];
    panel_clock_format(time(NULL), text);
    lv_obj_t *label = panel_widget_label(parent, text, font, PANEL_COLOR_TEXT);
    lv_timer_t *timer = lv_timer_create(refresh_clock, 1000, label);
    if (timer) lv_obj_add_event_cb(label, delete_clock_timer, LV_EVENT_DELETE, timer);
    return label;
}

lv_obj_t *panel_widget_entry_field(lv_obj_t *screen, const char *label, const char *placeholder,
                       lv_coord_t x, lv_coord_t y, lv_coord_t width, size_t max_length,
                       lv_event_cb_t input_callback)
{
    lv_obj_t *caption = panel_widget_label(screen, label, panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(caption, x, y);
    lv_obj_t *value = lv_textarea_create(screen);
    lv_obj_set_pos(value, x, y + 22);
    lv_obj_set_width(value, width);
    lv_textarea_set_one_line(value, true);
    lv_obj_set_height(value, 48);
    lv_textarea_set_max_length(value, max_length);
    lv_textarea_set_placeholder_text(value, placeholder);
    panel_theme_style_field(value);
    lv_obj_add_flag(value, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_add_event_cb(value, input_callback, LV_EVENT_PRESSED, NULL);
    return value;
}

lv_obj_t *panel_widget_entry_action(lv_obj_t *screen, const char *text, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(screen);
    lv_obj_set_pos(button, 324, 196);
    lv_obj_set_size(button, 140, 50);
    panel_widget_style_primary_button(button);
    lv_obj_t *label = panel_widget_label(button, text, panel_theme_font_body(), PANEL_COLOR_BACKGROUND);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    return button;
}

lv_obj_t *panel_widget_entry_keyboard(lv_obj_t *screen, lv_obj_t *textarea,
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

lv_obj_t *panel_widget_icon_plate(lv_obj_t *parent, const char *symbol,
                                  uint32_t color, lv_coord_t x,
                                  lv_coord_t y, lv_coord_t size)
{
    lv_obj_t *plate = lv_obj_create(parent);
    lv_obj_set_pos(plate, x, y);
    lv_obj_set_size(plate, size, size);
    lv_obj_set_style_radius(plate, 8, 0);
    lv_obj_set_style_bg_color(plate, panel_theme_color(PANEL_COLOR_SUNK), 0);
    lv_obj_set_style_bg_opa(plate, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(plate, 1, 0);
    lv_obj_set_style_border_color(plate, panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_pad_all(plate, 0, 0);
    lv_obj_clear_flag(plate,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *icon = panel_widget_label(
        plate, symbol, panel_theme_font_title(), color);
    lv_obj_center(icon);
    return icon;
}

void panel_widget_style_button(lv_obj_t *button, uint32_t color)
{
    panel_theme_style_button(button, (panel_color_t)color, false);
}

void panel_widget_style_primary_button(lv_obj_t *button)
{
    panel_theme_style_button(button, PANEL_COLOR_BRAND, true);
}

lv_obj_t *panel_widget_board_icon(lv_obj_t *row)
{
    // The first 37 of the logo's 121 columns contain the symbol. Crop before
    // the wordmark and scale the original artwork to fit the board row.
    lv_obj_t *crop = lv_obj_create(row);
    lv_obj_remove_style_all(crop);
    lv_obj_set_size(crop, 28, 25);
    lv_obj_align(crop, LV_ALIGN_LEFT_MID, 9, 0);
    lv_obj_clear_flag(crop, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *image = lv_img_create(crop);
    lv_img_set_src(image, &onofre_logo);
    lv_img_set_pivot(image, 0, 0);
    lv_img_set_zoom(image, 192);
    lv_obj_set_pos(image, 0, 0);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_CLICKABLE);
    return crop;
}

lv_obj_t *panel_widget_brand_logo(lv_obj_t *parent, lv_coord_t x,
                                  lv_coord_t y)
{
    lv_obj_t *brand = lv_img_create(parent);
    lv_img_set_src(brand,
                   panel_theme_color_scheme() == PANEL_COLOR_SCHEME_LIGHT
                       ? &onofre_logo_light
                       : &onofre_logo);
    lv_obj_set_pos(brand, x, y);
    return brand;
}

static lv_obj_t *icon_button(lv_obj_t *parent, lv_coord_t x,
                             const char *symbol, uint32_t color,
                             lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_pos(button, x, 0);
    lv_obj_set_size(button, 46, 46);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_radius(button, 8, 0);
    lv_obj_set_style_bg_color(
        button, panel_theme_color(PANEL_COLOR_SURFACE_RAISED), LV_STATE_PRESSED);
    if (callback) lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *icon = panel_widget_label(button, symbol,
                                        &lv_font_montserrat_28, color);
    lv_obj_align(icon, LV_ALIGN_CENTER, 0, HEADER_ICON_Y_OFFSET);
    return button;
}

lv_obj_t *panel_widget_header(lv_obj_t *screen, bool show_back,
                              lv_event_cb_t back_callback,
                              const char *status, uint32_t status_color,
                              bool action_leading,
                              const char *action_symbol,
                              lv_event_cb_t action_callback,
                              lv_obj_t **status_badge)
{
    lv_obj_t *header = lv_obj_create(screen);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_size(header, SCREEN_WIDTH, HEADER_HEIGHT);
    lv_obj_set_style_radius(header, 0, 0);
    const panel_color_t header_background =
        panel_theme_color_scheme() == PANEL_COLOR_SCHEME_DARK
            ? PANEL_COLOR_BACKGROUND : PANEL_COLOR_SURFACE;
    lv_obj_set_style_bg_color(header, panel_theme_color(header_background), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(header, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(header, panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    if (show_back)
        icon_button(header, 2, LV_SYMBOL_LEFT, PANEL_COLOR_MUTED,
                    back_callback);
    const bool has_action = action_symbol && action_symbol[0];
    if (!show_back && has_action && action_leading)
        icon_button(header, 2, action_symbol, PANEL_COLOR_BRAND,
                    action_callback);
    const lv_coord_t brand_x =
        (show_back || (has_action && action_leading)) ? 54 : 14;
    panel_widget_brand_logo(header, brand_x, -9);

    // Match the EasyIot WebUI header: brand first, then a quiet divider
    // before connection state and screen actions.
    lv_obj_t *brand_divider = lv_obj_create(header);
    lv_obj_set_pos(brand_divider, brand_x + 137, -6);
    lv_obj_set_size(brand_divider, 1, 32);
    lv_obj_set_style_bg_color(brand_divider,
                              panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_bg_opa(brand_divider, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(brand_divider, 0, 0);
    lv_obj_set_style_pad_all(brand_divider, 0, 0);
    lv_obj_clear_flag(brand_divider,
                      LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    if (has_action && !action_leading)
        icon_button(header, 424, action_symbol, PANEL_COLOR_BRAND,
                    action_callback);
    if (!status && !status_badge) return header;
    lv_obj_t *badge = panel_widget_label(
        header, status ? status : "OFFLINE", panel_theme_font_caption(),
        status_color);
    panel_theme_style_badge(badge, (panel_color_t)status_color);
    lv_obj_align(badge, LV_ALIGN_RIGHT_MID,
                 has_action && !action_leading ? -62 : -12, -12);
    if (status_badge) *status_badge = badge;
    return header;
}

lv_obj_t *panel_widget_page_heading_with_detail(lv_obj_t *screen, const char *title,
                                    const char *subtitle, lv_obj_t **detail_out)
{
    lv_obj_t *heading = panel_widget_label(
        screen, title, panel_theme_font_label(), PANEL_COLOR_MUTED);
    lv_obj_set_style_text_letter_space(heading, 2, 0);
    lv_obj_set_pos(heading, PAGE_MARGIN, 72);
    lv_obj_t *rule = lv_obj_create(screen);
    lv_obj_set_pos(rule, PAGE_MARGIN, 95);
    lv_obj_set_size(rule, subtitle && subtitle[0] ? 40 : PAGE_WIDTH, 2);
    lv_obj_set_style_radius(rule, 1, 0);
    lv_obj_set_style_bg_color(rule, panel_theme_color(PANEL_COLOR_BRAND), 0);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(rule, 0, 0);
    lv_obj_clear_flag(rule, LV_OBJ_FLAG_SCROLLABLE);
    if (detail_out) *detail_out = NULL;
    if (subtitle && subtitle[0]) {
        lv_obj_t *detail = panel_widget_label(
            screen, subtitle, panel_theme_font_caption(), PANEL_COLOR_MUTED);
        if (detail_out) *detail_out = detail;
        lv_obj_set_pos(detail, 64, 88);
        lv_obj_set_width(detail, PAGE_WIDTH - 48);
        lv_label_set_long_mode(detail, LV_LABEL_LONG_DOT);
    }
    return heading;
}

lv_obj_t *panel_widget_page_heading(lv_obj_t *screen, const char *title,
                                    const char *subtitle)
{
    return panel_widget_page_heading_with_detail(screen, title, subtitle, NULL);
}

lv_obj_t *panel_widget_section_heading(lv_obj_t *screen, const char *title,
                                       lv_coord_t y)
{
    lv_obj_t *label = panel_widget_label(
        screen, title, panel_theme_font_label(), PANEL_COLOR_MUTED);
    lv_obj_set_pos(label, PAGE_MARGIN, y);
    lv_obj_set_style_text_letter_space(label, 2, 0);

    lv_obj_t *rule = lv_obj_create(screen);
    lv_obj_set_pos(rule, PAGE_MARGIN, y + 22);
    lv_obj_set_size(rule, PAGE_WIDTH, 1);
    lv_obj_set_style_bg_color(rule, panel_theme_color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(rule, 0, 0);
    lv_obj_clear_flag(rule, LV_OBJ_FLAG_SCROLLABLE);
    return label;
}

lv_obj_t *panel_widget_footer_hint(lv_obj_t *screen, const char *text)
{
    lv_obj_t *label = panel_widget_label(
        screen, text, panel_theme_font_caption(), PANEL_COLOR_MUTED);
    lv_obj_set_width(label, PAGE_WIDTH);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    return label;
}

const char *panel_widget_feature_symbol(const easyiot_feature_t *feature)
{
    switch (panel_feature_visual_for(feature)) {
    case PANEL_FEATURE_VISUAL_LIGHT: return LV_SYMBOL_CHARGE;
    case PANEL_FEATURE_VISUAL_GARDEN_VALVE: return LV_SYMBOL_TINT;
    case PANEL_FEATURE_VISUAL_COVER: return LV_SYMBOL_UP;
    case PANEL_FEATURE_VISUAL_CLIMATE_SENSOR: return "\xC2\xB0";
    case PANEL_FEATURE_VISUAL_SENSOR: return LV_SYMBOL_EYE_OPEN;
    case PANEL_FEATURE_VISUAL_SWITCH:
    default: return LV_SYMBOL_POWER;
    }
}
