#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "easyiot_protocol.h"
#include "lvgl.h"

typedef struct {
    lv_obj_t *checks[EASYIOT_FEATURE_MAX];
    lv_obj_t *status;
    lv_obj_t *apply;
} panel_feature_selector_handles_t;

void panel_feature_selector_view_create(
    const char *device_name, const easyiot_feature_t *features,
    size_t feature_count, const bool *selected, lv_event_cb_t back_callback,
    lv_event_cb_t checkbox_callback, lv_event_cb_t apply_callback,
    panel_feature_selector_handles_t *handles);
