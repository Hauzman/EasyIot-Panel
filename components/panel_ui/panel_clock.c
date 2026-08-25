#include "panel_clock.h"

#include <stdio.h>
#include <string.h>

// 2024-01-01 00:00:00 UTC. Earlier values mean that no trustworthy local time
// has been supplied since boot. This is a sanity boundary, not a time source.
static const time_t MINIMUM_VALID_TIME = (time_t)1704067200;

bool panel_clock_format(time_t now, char output[PANEL_CLOCK_TEXT_SIZE])
{
    if (!output) return false;
    memcpy(output, "--:--", PANEL_CLOCK_TEXT_SIZE);
    if (now < MINIMUM_VALID_TIME) return false;

    struct tm local = {0};
    if (!localtime_r(&now, &local)) return false;
    if (snprintf(output, PANEL_CLOCK_TEXT_SIZE, "%02d:%02d",
                 local.tm_hour, local.tm_min) != PANEL_CLOCK_TEXT_SIZE - 1) {
        memcpy(output, "--:--", PANEL_CLOCK_TEXT_SIZE);
        return false;
    }
    return true;
}
