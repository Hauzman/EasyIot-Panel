#include "panel_theme.h"

static panel_color_scheme_t s_scheme = PANEL_COLOR_SCHEME_DARK;

void panel_theme_set_color_scheme(panel_color_scheme_t scheme)
{
    if (panel_color_scheme_valid(scheme)) s_scheme = scheme;
}

panel_color_scheme_t panel_theme_color_scheme(void)
{
    return s_scheme;
}

uint32_t panel_theme_color_hex(uint32_t dark_color)
{
    return panel_theme_palette_color(s_scheme, dark_color);
}

lv_color_t panel_theme_color(uint32_t dark_color)
{
    return lv_color_hex(panel_theme_color_hex(dark_color));
}

lv_color_t panel_theme_color_for_scheme(panel_color_scheme_t scheme,
                                        uint32_t dark_color)
{
    return lv_color_hex(panel_theme_palette_color(scheme, dark_color));
}

static lv_color_t color(panel_color_t value)
{
    return panel_theme_color((uint32_t)value);
}

void panel_theme_apply_screen(lv_obj_t *screen)
{
    lv_obj_set_style_bg_color(screen, color(PANEL_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(screen, color(PANEL_COLOR_TEXT), 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
}

void panel_theme_style_surface(lv_obj_t *object, bool raised)
{
    lv_obj_set_style_bg_color(
        object,
        color(raised ? PANEL_COLOR_SURFACE_RAISED : PANEL_COLOR_SURFACE), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(object, 16, 0);
    lv_obj_set_style_border_width(object, 1, 0);
    lv_obj_set_style_border_color(object, color(PANEL_COLOR_DIVIDER), 0);
    lv_obj_set_style_shadow_width(object, 0, 0);
}

void panel_theme_style_button(lv_obj_t *button, panel_color_t accent,
                              bool filled)
{
    panel_theme_style_surface(button, true);
    lv_obj_set_style_border_color(button, color(accent), LV_PART_MAIN);
    if (filled) {
        lv_obj_set_style_bg_color(button, color(accent), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_PART_MAIN);
        // Filled buttons carry their own text colour while held.
        lv_obj_set_style_bg_color(button, color(accent), LV_STATE_PRESSED);
    }
    lv_obj_set_style_text_color(button,
                                color(filled ? PANEL_COLOR_BACKGROUND
                                             : accent), 0);
    if (!filled)
        lv_obj_set_style_bg_color(button, color(PANEL_COLOR_SUNK),
                                  LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, color(accent), LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(button, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_outline_color(button, color(accent), LV_STATE_FOCUSED);
    lv_obj_set_style_outline_pad(button, 2, LV_STATE_FOCUSED);
    lv_obj_set_style_transform_zoom(button, 248, LV_STATE_PRESSED);
    lv_obj_set_style_opa(button, LV_OPA_50, LV_STATE_DISABLED);
}

void panel_theme_style_field(lv_obj_t *field)
{
    lv_obj_set_style_radius(field, 14, LV_PART_MAIN);
    lv_obj_set_style_bg_color(field, color(PANEL_COLOR_BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(field, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_text_color(field, color(PANEL_COLOR_TEXT), LV_PART_MAIN);
    lv_obj_set_style_text_font(field, panel_theme_font_label(), LV_PART_MAIN);
    lv_obj_set_style_text_color(field, color(PANEL_COLOR_MUTED),
                                LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_width(field, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(field, color(PANEL_COLOR_DIVIDER),
                                  LV_PART_MAIN);
    lv_obj_set_style_border_color(field, color(PANEL_COLOR_BRAND),
                                  LV_STATE_FOCUSED);
}

void panel_theme_style_picker(lv_obj_t *dropdown)
{
    panel_theme_style_field(dropdown);
    lv_obj_t *list = lv_dropdown_get_list(dropdown);
    const lv_font_t *font = panel_theme_font_body();
    const lv_coord_t spacing = 44 - lv_font_get_line_height(font);
    panel_theme_style_surface(list, false);
    lv_obj_set_style_max_width(list, 448, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_style_text_color(list, color(PANEL_COLOR_TEXT), 0);
    lv_obj_set_style_text_font(list, font, 0);
    lv_obj_set_style_text_font(list, font, LV_PART_SELECTED);
    lv_obj_set_style_text_line_space(list, spacing, 0);
    lv_obj_set_style_text_line_space(list, spacing, LV_PART_SELECTED);
    lv_obj_set_style_pad_ver(list, spacing / 2, 0);
    lv_obj_set_style_bg_color(list, color(PANEL_COLOR_ON_SURFACE),
                              LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(list, color(PANEL_COLOR_BRAND),
                                LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(list, color(PANEL_COLOR_SURFACE_RAISED),
                              LV_PART_SELECTED | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(list, color(PANEL_COLOR_TEXT),
                                LV_PART_SELECTED | LV_STATE_PRESSED);
}

void panel_theme_style_badge(lv_obj_t *badge, panel_color_t badge_color)
{
    lv_obj_set_style_text_color(badge, color(badge_color), 0);
    lv_obj_set_style_text_font(badge, panel_theme_font_caption(), 0);
    lv_obj_set_style_bg_color(badge, color(PANEL_COLOR_SURFACE_RAISED), 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(badge, 1, 0);
    lv_obj_set_style_border_color(badge, color(badge_color), 0);
    lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_hor(badge, 8, 0);
    lv_obj_set_style_pad_ver(badge, 4, 0);
}

void panel_theme_style_keyboard(lv_obj_t *keyboard)
{
    lv_obj_set_style_bg_color(keyboard, color(PANEL_COLOR_SURFACE),
                              LV_PART_MAIN);
    lv_obj_set_style_bg_opa(keyboard, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(keyboard, color(PANEL_COLOR_SURFACE_RAISED),
                              LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(keyboard, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard, color(PANEL_COLOR_TEXT),
                                LV_PART_ITEMS);
    lv_obj_set_style_text_font(keyboard, panel_theme_font_label(),
                               LV_PART_ITEMS);
    lv_obj_set_style_border_color(keyboard, color(PANEL_COLOR_DIVIDER),
                                  LV_PART_ITEMS);
    lv_obj_set_style_border_width(keyboard, 1, LV_PART_ITEMS);
}

const lv_font_t *panel_theme_font_title(void)
{
    return &lv_font_montserrat_20;
}

const lv_font_t *panel_theme_font_body(void)
{
    return &lv_font_montserrat_16;
}

const lv_font_t *panel_theme_font_label(void)
{
    return &lv_font_montserrat_14;
}

const lv_font_t *panel_theme_font_caption(void)
{
    return &lv_font_montserrat_14;
}
