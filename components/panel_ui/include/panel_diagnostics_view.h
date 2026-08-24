#pragma once

#include "lvgl.h"
#include "panel_ui.h"

void panel_diagnostics_view_create(const panel_ui_diagnostics_t *diagnostics,
                                   lv_event_cb_t back_callback);
