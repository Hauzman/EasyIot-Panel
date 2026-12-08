#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "easyiot_discovery.h"
#include "easyiot_protocol.h"
#include "lvgl.h"
#include "panel_ui_policy.h"
#include "panel_updates.h"

typedef enum {
    PANEL_DEVICES_TAB_DISCOVER,
    PANEL_DEVICES_TAB_DASHBOARD,
} panel_devices_tab_t;

typedef struct {
    panel_devices_tab_t active_tab;
    lv_obj_t *header_status;
    lv_obj_t *rescan;
    lv_obj_t *status;
    lv_obj_t *list;
} panel_devices_view_handles_t;

typedef struct {
    lv_obj_t *plain_icon;
    lv_obj_t *metadata;
    lv_obj_t *update_icon;
} panel_board_row_firmware_t;

typedef struct {
    const easyiot_discovered_device_t *device;
    size_t source_index;
    panel_board_row_firmware_t *firmware_widgets;
    bool discovered;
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
                               lv_event_cb_t check_boards_callback,
                               panel_devices_view_handles_t *handles);
void panel_devices_view_render(
    const panel_devices_view_handles_t *handles,
    const panel_devices_view_item_t *items, size_t item_count,
    const char *empty_text,
    lv_event_cb_t row_callback);

void panel_board_row_show_update(const panel_board_row_firmware_t *widgets, bool show);
void panel_board_row_update_firmware(const panel_board_row_firmware_t *widgets,
    const easyiot_discovered_device_t *device, bool discovered, const panel_board_offer_t *offer);
typedef struct {
    lv_obj_t *title;
    lv_obj_t *address_label;
    lv_obj_t *address;
    lv_obj_t *firmware;
    lv_obj_t *status;
    lv_obj_t *update;
    lv_obj_t *remove;
} panel_board_detail_handles_t;

void panel_board_detail_update_identity(const panel_board_detail_handles_t *handles,
    const easyiot_discovered_device_t *device, bool discovered);
void panel_board_detail_update_action(const panel_board_detail_handles_t *handles,
                                     panel_ui_board_update_state_t state, bool can_update);
void panel_board_detail_update_firmware(lv_obj_t *label, const char *fallback, bool discovered,
                                        const panel_board_offer_t *offer);
lv_obj_t *panel_board_detail_view_create(
    const easyiot_discovered_device_t *device, bool discovered,
    const easyiot_feature_t *const *features, size_t count,
    lv_event_cb_t back, lv_event_cb_t choose,
    lv_event_cb_t remove_controls, lv_event_cb_t remove_board, lv_event_cb_t update_board,
    panel_board_detail_handles_t *handles);
