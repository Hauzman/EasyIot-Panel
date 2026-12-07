#include <cstdio>
#include <cstdlib>

#include "panel_theme_palette.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    require(panel_color_scheme_valid(PANEL_COLOR_SCHEME_DARK) &&
                panel_color_scheme_valid(PANEL_COLOR_SCHEME_LIGHT) &&
                !panel_color_scheme_valid((panel_color_scheme_t)2),
            "only the two persisted schemes may be accepted");
    require(panel_theme_palette_color(PANEL_COLOR_SCHEME_DARK, 0x080B0F) ==
                0x000000 &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_DARK, 0x0F151C) ==
                0x1C1F1A &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_DARK, 0x97D700) ==
                0xA8D540,
            "dark mode must use black behind charcoal cards and a lime accent");
    require(panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0x080B0F) ==
                0xF4F6F8 &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0xDFE7EE) ==
                0x17212B &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0x97D700) ==
                0x477000,
            "light mode must map background, text, and brand roles");
    require(panel_theme_palette_color(PANEL_COLOR_SCHEME_DARK, 0x97D701) ==
                0xA8D540 &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0x97D701) ==
                0x78B800 &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0x1D2819) ==
                0xD7F0A3,
            "ON accent and surface must stay lemon-bright and visible");
    require(panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0xEEBF41) ==
                0x7A5A00 &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0x4EACE4) ==
                0x1B618C &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0x529D53) ==
                0x286B2B &&
                panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0xE06D3D) ==
                0x9A3D1F,
            "light mode must retain sensor hues with readable dark shades");
    require(panel_theme_palette_color(PANEL_COLOR_SCHEME_LIGHT, 0x123456) ==
                0x123456,
            "unknown non-theme colors must pass through unchanged");
    require(panel_theme_palette_color((panel_color_scheme_t)99, 0x080B0F) ==
                0x000000,
            "an invalid in-memory scheme must fail closed to dark colors");
    return 0;
}
