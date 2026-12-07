#include "panel_theme_palette.h"

typedef struct {
    uint32_t token;
    uint32_t dark;
    uint32_t light;
} color_pair_t;

static const color_pair_t COLORS[] = {
    {0x080B0F, 0x000000, 0xF4F6F8}, {0x0F151C, 0x1C1F1A, 0xFFFFFF},
    {0x151D26, 0x232521, 0xEAF0F5}, {0x1E2833, 0x343931, 0xC6D0D9},
    {0xDFE7EE, 0xF2F4EC, 0x17212B}, {0x7C8B9A, 0xA9AFA2, 0x5E6B78},
    {0x97D700, 0xA8D540, 0x477000}, {0x43C78A, 0x43C78A, 0x157347},
    {0xF5A623, 0xF5A623, 0xA85D00}, {0xE5484D, 0xFF6265, 0xC92A2A},
    {0x5B9BD5, 0x7CC4E3, 0x2F6FA3}, {0x1B232C, 0x30352E, 0xDDE5EC},
    {0x34455A, 0x454D3F, 0xC8D6E2}, {0x1D2819, 0x28331B, 0xD7F0A3},
    {0x97D701, 0xA8D540, 0x78B800},
    // Preserve the D1Pro sensor hues with light-surface contrast.
    {0xEEBF41, 0xEEBF41, 0x7A5A00}, {0x4EACE4, 0x4EACE4, 0x1B618C},
    {0x529D53, 0x529D53, 0x286B2B}, {0xE06D3D, 0xE06D3D, 0x9A3D1F},
};

uint32_t panel_theme_palette_color(panel_color_scheme_t scheme,
                                   uint32_t dark_color)
{
    for (unsigned index = 0; index < sizeof(COLORS) / sizeof(COLORS[0]);
         ++index)
        if (COLORS[index].token == dark_color)
            return scheme == PANEL_COLOR_SCHEME_LIGHT ? COLORS[index].light
                                                       : COLORS[index].dark;
    return dark_color;
}
