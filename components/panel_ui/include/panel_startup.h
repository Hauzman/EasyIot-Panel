#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "panel_wifi_state.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_STARTUP_DISPLAY_READY,
    PANEL_STARTUP_WIFI_READY,
    PANEL_STARTUP_DISCOVERY_READY,
    PANEL_STARTUP_SESSION_READY,
    PANEL_STARTUP_FINDING_NETWORK,
    PANEL_STARTUP_JOINING_NETWORK,
    PANEL_STARTUP_NETWORK_JOINED,
    PANEL_STARTUP_OPEN_HOME,
    PANEL_STARTUP_OPEN_SETUP,
} panel_startup_stage_t;

typedef struct {
    uint8_t percent;
    const char *status;
} panel_startup_info_t;

enum { PANEL_STARTUP_MINIMUM_MS = 900, PANEL_STARTUP_WIFI_TIMEOUT_MS = 15000 };

panel_startup_stage_t panel_startup_network_stage(bool received_state,
    panel_wifi_state_t state, uint32_t elapsed_ms);
panel_startup_info_t panel_startup_info(panel_startup_stage_t stage);

#ifdef __cplusplus
}
#endif
