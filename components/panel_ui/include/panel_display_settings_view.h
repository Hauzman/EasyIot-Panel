#pragma once

#include "lvgl.h"
#include "panel_display_power.h"

typedef struct {
    lv_obj_t *timeout;
    lv_obj_t *menu_timeout;
    lv_obj_t *save;
    lv_obj_t *status;
} panel_display_settings_handles_t;

void panel_display_settings_view_create(
    panel_display_settings_t settings, lv_event_cb_t back_callback,
    lv_event_cb_t save_callback, panel_display_settings_handles_t *handles);
