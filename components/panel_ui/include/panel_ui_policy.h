#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "easyiot_session.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_STATUS_NEUTRAL,
    PANEL_STATUS_HEALTHY,
    PANEL_STATUS_WARNING,
    PANEL_STATUS_ERROR,
} panel_status_role_t;

typedef struct {
    const char *text;
    panel_status_role_t role;
} panel_session_status_t;

bool panel_ui_parse_port(const char *text, uint16_t *port);
panel_session_status_t panel_ui_session_status(easyiot_session_state_t state);

#ifdef __cplusplus
}
#endif
