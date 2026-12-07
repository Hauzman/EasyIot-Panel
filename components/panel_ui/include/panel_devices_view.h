#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "easyiot_discovery.h"
#include "lvgl.h"
#include "panel_ui_policy.h"

typedef enum {
    PANEL_DEVICES_TAB_DISCOVER,
    PANEL_DEVICES_TAB_DASHBOARD,
} panel_devices_tab_t;

typedef struct {
    panel_devices_tab_t active_tab;
    lv_obj_t *header_status;
    lv_obj_t *status;
    lv_obj_t *list;
} panel_devices_view_handles_t;

typedef struct {
    const easyiot_discovered_device_t *device;
    size_t source_index;
    bool saved;
    bool discovered;
    size_t dashboard_control_count;
    bool session_known;
    panel_session_status_t session_status;
} panel_devices_view_item_t;

void panel_devices_view_create(bool show_back, bool wifi_online,
                               panel_devices_tab_t active_tab,
                               bool show_offline_saved,
                               lv_event_cb_t back_callback,
                               lv_event_cb_t saved_tab_callback,
                               lv_event_cb_t add_tab_callback,
                               lv_event_cb_t manual_callback,
                               lv_event_cb_t rescan_callback,
                               lv_event_cb_t offline_filter_callback,
                               panel_devices_view_handles_t *handles);
void panel_devices_view_render(
    const panel_devices_view_handles_t *handles,
    const panel_devices_view_item_t *items, size_t item_count,
    const char *empty_text,
    lv_event_cb_t row_callback, lv_event_cb_t dashboard_remove_callback,
    lv_event_cb_t saved_remove_callback,
    lv_obj_t **row_status_handles);
