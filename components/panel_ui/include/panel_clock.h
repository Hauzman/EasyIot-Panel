#pragma once

#include <stdbool.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { PANEL_CLOCK_TEXT_SIZE = 6 };

// Formats a locally configured wall clock as HH:MM. An unset ESP system clock
// is reported explicitly instead of presenting the Unix epoch as real time.
bool panel_clock_format(time_t now, char output[PANEL_CLOCK_TEXT_SIZE]);

#ifdef __cplusplus
}
#endif
