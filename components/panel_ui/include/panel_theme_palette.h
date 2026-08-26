#pragma once

#include <stdint.h>

#include "panel_appearance.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t panel_theme_palette_color(panel_color_scheme_t scheme,
                                   uint32_t dark_color);

#ifdef __cplusplus
}
#endif
