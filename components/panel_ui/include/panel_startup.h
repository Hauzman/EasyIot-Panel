#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_STARTUP_DISPLAY_READY,
    PANEL_STARTUP_WIFI_READY,
    PANEL_STARTUP_DISCOVERY_READY,
    PANEL_STARTUP_SESSION_READY,
    PANEL_STARTUP_COMPLETE,
} panel_startup_stage_t;

typedef struct {
    uint8_t percent;
    const char *status;
} panel_startup_info_t;

panel_startup_info_t panel_startup_info(panel_startup_stage_t stage);

#ifdef __cplusplus
}
#endif
