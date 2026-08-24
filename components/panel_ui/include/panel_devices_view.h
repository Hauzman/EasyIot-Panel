#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "easyiot_discovery.h"
#include "lvgl.h"

typedef struct {
    lv_obj_t *status;
    lv_obj_t *list;
} panel_devices_view_handles_t;

typedef struct {
    const easyiot_discovered_device_t *device;
    bool saved;
    bool discovered;
    size_t dashboard_control_count;
} panel_devices_view_item_t;

void panel_devices_view_create(bool show_back, lv_event_cb_t back_callback,
                               lv_event_cb_t manual_callback,
                               lv_event_cb_t rescan_callback,
                               panel_devices_view_handles_t *handles);
void panel_devices_view_render(
    const panel_devices_view_handles_t *handles,
    const panel_devices_view_item_t *items, size_t item_count,
    lv_event_cb_t row_callback, lv_obj_t **row_status_handles);
