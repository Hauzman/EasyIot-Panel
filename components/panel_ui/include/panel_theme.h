#pragma once

#include <stdint.h>

#include "lvgl.h"
#include "panel_theme_palette.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_COLOR_BACKGROUND = 0x080B0F,
    PANEL_COLOR_SURFACE = 0x0F151C,
    PANEL_COLOR_SURFACE_RAISED = 0x151D26,
    PANEL_COLOR_DIVIDER = 0x1E2833,
    PANEL_COLOR_TEXT = 0xDFE7EE,
    PANEL_COLOR_MUTED = 0x7C8B9A,
    PANEL_COLOR_BRAND = 0x97D700,
    PANEL_COLOR_HEALTHY = 0x43C78A,
    PANEL_COLOR_WARNING = 0xF5A623,
    PANEL_COLOR_ERROR = 0xE5484D,
    PANEL_COLOR_INFO = 0x5B9BD5,
    PANEL_COLOR_SUNK = 0x1B232C,
    PANEL_COLOR_HOVER = 0x34455A,
    PANEL_COLOR_ON_SURFACE = 0x1D2819,
    // A semantic token, not a literal dark colour. The palette resolves it to
    // the original lemon accent in Dark mode and a stronger visible accent in
    // Light mode, while PANEL_COLOR_BRAND remains the readable text colour.
    PANEL_COLOR_ON_ACCENT = 0x97D701,
} panel_color_t;

void panel_theme_set_color_scheme(panel_color_scheme_t scheme);
panel_color_scheme_t panel_theme_color_scheme(void);
uint32_t panel_theme_color_hex(uint32_t dark_color);
lv_color_t panel_theme_color(uint32_t dark_color);
lv_color_t panel_theme_color_for_scheme(panel_color_scheme_t scheme,
                                        uint32_t dark_color);

void panel_theme_apply_screen(lv_obj_t *screen);
void panel_theme_style_surface(lv_obj_t *object, bool raised);
void panel_theme_style_button(lv_obj_t *button, panel_color_t accent,
                              bool filled);
void panel_theme_style_field(lv_obj_t *field);
void panel_theme_style_badge(lv_obj_t *badge, panel_color_t color);
void panel_theme_style_keyboard(lv_obj_t *keyboard);

const lv_font_t *panel_theme_font_title(void);
const lv_font_t *panel_theme_font_body(void);
const lv_font_t *panel_theme_font_label(void);
const lv_font_t *panel_theme_font_caption(void);

#ifdef __cplusplus
}
#endif
