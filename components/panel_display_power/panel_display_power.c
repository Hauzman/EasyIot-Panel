#include "panel_display_power.h"

bool panel_display_timeout_valid(panel_display_timeout_t timeout)
{
    return timeout >= PANEL_DISPLAY_TIMEOUT_ALWAYS_ON &&
           timeout < PANEL_DISPLAY_TIMEOUT_COUNT;
}

bool panel_display_settings_valid(panel_display_settings_t settings)
{
    return panel_display_timeout_valid(settings.screen) &&
           settings.menu >= PANEL_MENU_TIMEOUT_OFF && settings.menu < PANEL_MENU_TIMEOUT_COUNT;
}

uint32_t panel_menu_timeout_seconds(panel_menu_timeout_t timeout)
{
    switch (timeout) {
    case PANEL_MENU_TIMEOUT_5_SECONDS: return 5;
    case PANEL_MENU_TIMEOUT_15_SECONDS: return 15;
    case PANEL_MENU_TIMEOUT_30_SECONDS: return 30;
    default: return 0;
    }
}

uint32_t panel_display_timeout_seconds(panel_display_timeout_t timeout)
{
    switch (timeout) {
    case PANEL_DISPLAY_TIMEOUT_30_SECONDS: return 30;
    case PANEL_DISPLAY_TIMEOUT_1_MINUTE: return 60;
    case PANEL_DISPLAY_TIMEOUT_5_MINUTES: return 5 * 60;
    case PANEL_DISPLAY_TIMEOUT_15_MINUTES: return 15 * 60;
    case PANEL_DISPLAY_TIMEOUT_ALWAYS_ON:
    default: return 0;
    }
}

const char *panel_display_timeout_label(panel_display_timeout_t timeout)
{
    switch (timeout) {
    case PANEL_DISPLAY_TIMEOUT_30_SECONDS: return "30 seconds";
    case PANEL_DISPLAY_TIMEOUT_1_MINUTE: return "1 minute";
    case PANEL_DISPLAY_TIMEOUT_5_MINUTES: return "5 minutes";
    case PANEL_DISPLAY_TIMEOUT_15_MINUTES: return "15 minutes";
    case PANEL_DISPLAY_TIMEOUT_ALWAYS_ON: return "Always on";
    default: return "Unknown";
    }
}

panel_display_touch_result_t panel_display_touch_update(
    panel_display_touch_policy_t *policy, bool display_on, bool pressed)
{
    panel_display_touch_result_t result = {0};
    if (!policy) return result;

    if (!pressed) {
        policy->previous_pressed = false;
        policy->suppress_until_release = false;
        return result;
    }

    if (!display_on) {
        policy->previous_pressed = true;
        policy->suppress_until_release = true;
        result.wake_display = true;
        return result;
    }

    if (policy->suppress_until_release) {
        policy->previous_pressed = true;
        return result;
    }

    result.deliver_press = true;
    if (!policy->previous_pressed) result.record_activity = true;
    policy->previous_pressed = true;
    return result;
}
