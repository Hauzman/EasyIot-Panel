#pragma once

#include <stdbool.h>

#include "lvgl.h"

void panel_settings_view_create(bool wifi_online,
                                lv_event_cb_t back_callback,
                                lv_event_cb_t devices_callback,
                                lv_event_cb_t wifi_callback,
                                lv_event_cb_t diagnostics_callback);
