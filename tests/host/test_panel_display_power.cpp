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

    const unsigned menu_seconds[] = {0, 5, 15, 30};
    static_assert(sizeof(menu_seconds) / sizeof(*menu_seconds) == PANEL_MENU_TIMEOUT_COUNT);
    for (unsigned i = 0; i < PANEL_MENU_TIMEOUT_COUNT; ++i) {
        const auto menu = static_cast<panel_menu_timeout_t>(i);
        assert(panel_menu_timeout_seconds(menu) == menu_seconds[i]);
        assert(panel_display_settings_valid({PANEL_DISPLAY_TIMEOUT_ALWAYS_ON, menu}));
    }
    assert(!panel_display_settings_valid({PANEL_DISPLAY_TIMEOUT_COUNT, PANEL_MENU_TIMEOUT_OFF}));
    assert(!panel_display_settings_valid({PANEL_DISPLAY_TIMEOUT_30_SECONDS, PANEL_MENU_TIMEOUT_COUNT}));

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
