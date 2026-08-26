#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "easyiot_session.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_DEBUG_TRACE_NONE,
    PANEL_DEBUG_TRACE_SSE,
    PANEL_DEBUG_TRACE_CONFIG_CONFIRMATION,
} panel_debug_trace_source_t;

bool panel_debug_trace_classify(easyiot_session_state_t state,
                                bool has_actual_state,
                                panel_debug_trace_source_t *source);
const char *panel_debug_trace_source_label(panel_debug_trace_source_t source);
const char *panel_debug_trace_state_label(int32_t state);

#ifdef __cplusplus
}
#endif
