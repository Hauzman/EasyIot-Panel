#pragma once

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    lv_event_cb_t close;
    lv_event_cb_t dashboard;
    lv_event_cb_t arrange_controls;
    lv_event_cb_t add_board;
    lv_event_cb_t dashboard_boards;
    lv_event_cb_t settings;
} panel_navigation_callbacks_t;

lv_obj_t *panel_navigation_view_create(
    lv_obj_t *screen, const panel_navigation_callbacks_t *callbacks);

#ifdef __cplusplus
}
#endif
