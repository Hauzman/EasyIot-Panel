#include "panel_debug_trace.h"

bool panel_debug_trace_classify(easyiot_session_state_t state,
                                bool has_actual_state,
                                panel_debug_trace_source_t *source)
{
    if (!source) return false;
    *source = PANEL_DEBUG_TRACE_NONE;
    if (!has_actual_state) return false;
    if (state == EASYIOT_SESSION_LIVE_UPDATE) {
        *source = PANEL_DEBUG_TRACE_SSE;
        return true;
    }
    if (state == EASYIOT_SESSION_COMMAND_CONFIRMED) {
        *source = PANEL_DEBUG_TRACE_CONFIG_CONFIRMATION;
        return true;
    }
    return false;
}

const char *panel_debug_trace_source_label(panel_debug_trace_source_t source)
{
    switch (source) {
    case PANEL_DEBUG_TRACE_SSE:
        return "SSE live update";
    case PANEL_DEBUG_TRACE_CONFIG_CONFIRMATION:
        return "fresh /config confirmation";
    case PANEL_DEBUG_TRACE_NONE:
    default:
        return "unavailable";
    }
}

const char *panel_debug_trace_state_label(int32_t state)
{
    if (state == 0) return "OFF";
    if (state == 100) return "ON";
    return "VALUE";
}
