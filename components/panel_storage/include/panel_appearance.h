#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_COLOR_SCHEME_DARK = 0,
    PANEL_COLOR_SCHEME_LIGHT = 1,
} panel_color_scheme_t;

static inline bool panel_color_scheme_valid(panel_color_scheme_t scheme)
{
    return scheme == PANEL_COLOR_SCHEME_DARK ||
           scheme == PANEL_COLOR_SCHEME_LIGHT;
}

#ifdef __cplusplus
}
#endif
