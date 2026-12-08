#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "lvgl.h"

typedef struct {
    const char *name;
    uint8_t slot;
    bool offline;
    void *event_user_data;
} panel_arrange_tile_t;

typedef struct {
    lv_obj_t *cards[9];
    lv_obj_t *numbers[9];
    lv_obj_t *slots[9];
    lv_obj_t *target;
    lv_obj_t *status;
    lv_obj_t *save;
    lv_obj_t *cancel;
} panel_arrange_view_handles_t;

void panel_arrange_view_create(const panel_arrange_tile_t *tiles,
                               size_t tile_count, bool dirty, bool saving,
                               lv_event_cb_t cancel_callback,
                               lv_event_cb_t save_callback,
                               lv_event_cb_t tile_callback,
                               panel_arrange_view_handles_t *handles);
