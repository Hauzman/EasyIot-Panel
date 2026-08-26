#pragma once

#include "lvgl.h"
#include "panel_time.h"

typedef struct {
    lv_obj_t *timezone;
    lv_obj_t *save;
    lv_obj_t *status;
} panel_time_settings_handles_t;

void panel_time_settings_view_create(
    panel_timezone_t timezone, lv_event_cb_t back_callback,
    lv_event_cb_t save_callback, panel_time_settings_handles_t *handles);
