#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dashboard_model.h"
#include "lvgl.h"

typedef struct {
    lv_obj_t *card;
    lv_obj_t *state;
    lv_obj_t *icon;
} panel_dashboard_tile_handles_t;

typedef struct {
    const char *name;
    bool is_on;
    void *event_user_data;
} panel_dashboard_tile_t;

void panel_dashboard_view_create(
    bool wifi_online, const panel_dashboard_tile_t *tiles, size_t tile_count,
    lv_event_cb_t settings_callback, lv_event_cb_t tile_callback,
    panel_dashboard_tile_handles_t *handles, lv_obj_t **wifi_badge,
    lv_obj_t **health_badge);

void panel_dashboard_view_set_health(lv_obj_t *badge,
                                     dashboard_health_t health);
void panel_dashboard_view_set_tile_enabled(
    const panel_dashboard_tile_handles_t *handles, bool enabled);
void panel_dashboard_view_update_tile(
    const panel_dashboard_tile_handles_t *handles, bool is_on,
    const char *action, uint32_t color, bool exceptional);
