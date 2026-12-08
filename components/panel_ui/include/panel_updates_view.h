#pragma once

#include "lvgl.h"
#include "panel_updates.h"

typedef struct {
    lv_obj_t *target_row;
    lv_obj_t *target_label;
    lv_obj_t *target_version;
    lv_obj_t *status;
    lv_obj_t *activity;
    lv_obj_t *install;
} panel_updates_view_handles_t;

void panel_updates_view_create(const char *installed, lv_event_cb_t back,
                               lv_event_cb_t install,
                               panel_updates_view_handles_t *handles);
void panel_updates_view_render(const panel_updates_view_handles_t *handles,
                               const panel_update_result_t *result,
                               bool wifi_online);
