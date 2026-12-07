#pragma once

#include <stdbool.h>

#include "lvgl.h"
#include "panel_appearance.h"
#include "panel_display_power.h"
#include "panel_time.h"

void panel_settings_view_create(bool wifi_online,
                                panel_color_scheme_t color_scheme,
                                panel_timezone_t timezone,
                                lv_event_cb_t back_callback,
                                lv_event_cb_t devices_callback,
                                lv_event_cb_t wifi_callback,
                                lv_event_cb_t appearance_callback,
                                lv_obj_t **appearance_detail,
                                panel_display_timeout_t display_timeout,
                                lv_event_cb_t display_callback,
                                lv_event_cb_t time_callback,
                                lv_event_cb_t updates_callback,
                                lv_event_cb_t diagnostics_callback);
