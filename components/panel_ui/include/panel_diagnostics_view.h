#pragma once

#include "lvgl.h"
#include "panel_ui.h"

typedef struct {
    lv_obj_t *badge;
    lv_obj_t *sensor_status;
    lv_obj_t *firmware;
    lv_obj_t *uptime;
    lv_obj_t *heap;
    lv_obj_t *stack;
    lv_obj_t *wifi;
    lv_obj_t *networks;
    lv_obj_t *wifi_issue;
    lv_obj_t *boards;
    lv_obj_t *slots;
    lv_obj_t *recoveries;
    lv_obj_t *local_issue;
} panel_diagnostics_handles_t;

void panel_diagnostics_view_create(panel_diagnostics_handles_t *handles, lv_event_cb_t back);
void panel_diagnostics_view_refresh(panel_diagnostics_handles_t *handles,
                                    const panel_ui_diagnostics_t *snapshot);
