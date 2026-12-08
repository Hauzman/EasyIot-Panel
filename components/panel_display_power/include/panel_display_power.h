#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_DISPLAY_TIMEOUT_ALWAYS_ON = 0,
    PANEL_DISPLAY_TIMEOUT_30_SECONDS,
    PANEL_DISPLAY_TIMEOUT_1_MINUTE,
    PANEL_DISPLAY_TIMEOUT_5_MINUTES,
    PANEL_DISPLAY_TIMEOUT_15_MINUTES,
    PANEL_DISPLAY_TIMEOUT_COUNT,
} panel_display_timeout_t;

typedef enum {
    PANEL_MENU_TIMEOUT_OFF = 0,
    PANEL_MENU_TIMEOUT_5_SECONDS,
    PANEL_MENU_TIMEOUT_15_SECONDS,
    PANEL_MENU_TIMEOUT_30_SECONDS,
    PANEL_MENU_TIMEOUT_COUNT,
} panel_menu_timeout_t;

typedef struct {
    panel_display_timeout_t screen;
    panel_menu_timeout_t menu;
} panel_display_settings_t;

bool panel_display_settings_valid(panel_display_settings_t settings);
uint32_t panel_menu_timeout_seconds(panel_menu_timeout_t timeout);

typedef struct {
    bool previous_pressed;
    bool suppress_until_release;
} panel_display_touch_policy_t;

typedef struct {
    bool deliver_press;
    bool wake_display;
    bool record_activity;
} panel_display_touch_result_t;

bool panel_display_timeout_valid(panel_display_timeout_t timeout);
uint32_t panel_display_timeout_seconds(panel_display_timeout_t timeout);
const char *panel_display_timeout_label(panel_display_timeout_t timeout);
panel_display_touch_result_t panel_display_touch_update(
    panel_display_touch_policy_t *policy, bool display_on, bool pressed);

#ifdef __cplusplus
}
#endif
