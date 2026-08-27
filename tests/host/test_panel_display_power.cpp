#include <cassert>
#include <cstring>

extern "C" {
#include "panel_display_power.h"
}

int main()
{
    assert(panel_display_timeout_valid(PANEL_DISPLAY_TIMEOUT_ALWAYS_ON));
    assert(panel_display_timeout_valid(PANEL_DISPLAY_TIMEOUT_15_MINUTES));
    assert(!panel_display_timeout_valid(PANEL_DISPLAY_TIMEOUT_COUNT));
    assert(panel_display_timeout_seconds(PANEL_DISPLAY_TIMEOUT_ALWAYS_ON) == 0);
    assert(panel_display_timeout_seconds(PANEL_DISPLAY_TIMEOUT_30_SECONDS) == 30);
    assert(panel_display_timeout_seconds(PANEL_DISPLAY_TIMEOUT_5_MINUTES) == 300);
    assert(std::strcmp(panel_display_timeout_label(
                           PANEL_DISPLAY_TIMEOUT_1_MINUTE),
                       "1 minute") == 0);

    panel_display_touch_policy_t policy{};
    panel_display_touch_result_t result =
        panel_display_touch_update(&policy, false, true);
    assert(result.wake_display);
    assert(!result.deliver_press);
    assert(!result.record_activity);

    result = panel_display_touch_update(&policy, true, true);
    assert(!result.wake_display);
    assert(!result.deliver_press);
    assert(!result.record_activity);

    result = panel_display_touch_update(&policy, true, false);
    assert(!result.deliver_press);
    result = panel_display_touch_update(&policy, true, true);
    assert(result.deliver_press);
    assert(result.record_activity);
    result = panel_display_touch_update(&policy, true, true);
    assert(result.deliver_press);
    assert(!result.record_activity);
    return 0;
}
