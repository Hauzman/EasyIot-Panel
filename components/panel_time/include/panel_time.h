#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef ESP_PLATFORM
#include "esp_err.h"
#else
typedef int esp_err_t;
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_TIMEZONE_UTC,
    PANEL_TIMEZONE_BUCHAREST,
    PANEL_TIMEZONE_LONDON,
    PANEL_TIMEZONE_BERLIN,
    PANEL_TIMEZONE_NEW_YORK,
    PANEL_TIMEZONE_LOS_ANGELES,
    PANEL_TIMEZONE_COUNT,
} panel_timezone_t;

bool panel_timezone_valid(panel_timezone_t timezone);
const char *panel_timezone_label(panel_timezone_t timezone);
const char *panel_timezone_posix(panel_timezone_t timezone);

#ifdef ESP_PLATFORM
esp_err_t panel_time_init(panel_timezone_t timezone);
esp_err_t panel_time_set_timezone(panel_timezone_t timezone);
#endif

#ifdef __cplusplus
}
#endif
