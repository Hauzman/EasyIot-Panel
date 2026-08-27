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

typedef struct {
    panel_environment_link_state_t state;
    uint8_t fresh_kind_count;
    uint32_t accepted_frame_count;
} panel_environment_diagnostics_t;

esp_err_t panel_environment_init(void);
bool panel_environment_receive(panel_environment_event_t *event,
                               TickType_t wait_ticks);
void panel_environment_get_diagnostics(
    panel_environment_diagnostics_t *diagnostics);
// Returns lifetime minimum free stack bytes, or UINT32_MAX before task creation.
uint32_t panel_environment_task_stack_headroom_bytes(void);

#ifdef __cplusplus
}
#endif
