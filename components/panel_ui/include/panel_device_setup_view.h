#pragma once

#include "easyiot_discovery.h"
#include "lvgl.h"

typedef struct {
    lv_obj_t *host;
    lv_obj_t *mode_label;
    lv_obj_t *port;
    lv_obj_t *username;
    lv_obj_t *password;
    lv_obj_t *status_badge;
    lv_obj_t *status;
    lv_obj_t *connect;
    lv_obj_t *keyboard;
} panel_device_setup_handles_t;

void panel_device_setup_view_create_manual(
    lv_event_cb_t back_callback, lv_event_cb_t continue_callback,
    lv_event_cb_t input_callback, lv_event_cb_t keyboard_callback,
    lv_event_cb_t address_mode_callback, panel_device_setup_handles_t *handles);
void panel_device_setup_view_create_login(
    const easyiot_discovered_device_t *device, lv_event_cb_t back_callback,
    lv_event_cb_t login_callback, lv_event_cb_t input_callback,
    lv_event_cb_t keyboard_callback, panel_device_setup_handles_t *handles);
