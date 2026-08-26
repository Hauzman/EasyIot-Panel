#include <cassert>
#include <cstring>

#include "panel_debug_trace.h"

int main()
{
    panel_debug_trace_source_t source = PANEL_DEBUG_TRACE_NONE;
    assert(panel_debug_trace_classify(EASYIOT_SESSION_LIVE_UPDATE, true,
                                      &source));
    assert(source == PANEL_DEBUG_TRACE_SSE);
    assert(std::strcmp(panel_debug_trace_source_label(source),
                       "SSE live update") == 0);

    assert(panel_debug_trace_classify(EASYIOT_SESSION_COMMAND_CONFIRMED, true,
                                      &source));
    assert(source == PANEL_DEBUG_TRACE_CONFIG_CONFIRMATION);
    assert(std::strcmp(panel_debug_trace_source_label(source),
                       "fresh /config confirmation") == 0);

    assert(!panel_debug_trace_classify(EASYIOT_SESSION_LIVE_UPDATE, false,
                                       &source));
    assert(source == PANEL_DEBUG_TRACE_NONE);
    assert(!panel_debug_trace_classify(EASYIOT_SESSION_COMMAND_PENDING, true,
                                       &source));
    assert(!panel_debug_trace_classify(EASYIOT_SESSION_COMMAND_UNCONFIRMED,
                                       true, &source));
    assert(!panel_debug_trace_classify(EASYIOT_SESSION_COMMAND_CONFIRMED, true,
                                       nullptr));

    assert(std::strcmp(panel_debug_trace_state_label(0), "OFF") == 0);
    assert(std::strcmp(panel_debug_trace_state_label(100), "ON") == 0);
    assert(std::strcmp(panel_debug_trace_state_label(42), "VALUE") == 0);
    return 0;
}
