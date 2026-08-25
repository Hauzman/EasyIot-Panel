#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "panel_environment_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_ENVIRONMENT_READING,
    PANEL_ENVIRONMENT_STALE,
} panel_environment_event_state_t;

typedef struct {
    panel_environment_event_state_t state;
    panel_environment_reading_t reading;
} panel_environment_event_t;

esp_err_t panel_environment_init(void);
bool panel_environment_receive(panel_environment_event_t *event,
                               TickType_t wait_ticks);

#ifdef __cplusplus
}
#endif
