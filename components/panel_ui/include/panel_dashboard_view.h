#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "dashboard_model.h"
#include "panel_feature_visual.h"
#include "lvgl.h"

typedef struct {
    lv_obj_t *card;
    lv_obj_t *state;
    lv_obj_t *icon;
    lv_obj_t *reconnect_icon;
} panel_dashboard_tile_handles_t;

typedef struct {
    lv_obj_t *card;
    lv_obj_t *status;
    lv_obj_t *values[4];
} panel_dashboard_environment_handles_t;

typedef struct {
    float values[4];
    bool valid[4];
    bool stale[4];
} panel_dashboard_environment_t;

typedef struct {
    const char *name;
    bool is_on;
    bool interactive;
    bool has_temperature;
    bool has_humidity;
    float temperature;
    float humidity;
    panel_feature_visual_t visual;
    void *event_user_data;
} panel_dashboard_tile_t;

void panel_dashboard_view_create(
    bool wifi_online, const panel_dashboard_tile_t *tiles, size_t tile_count,
    lv_event_cb_t settings_callback, lv_event_cb_t tile_callback,
    panel_dashboard_tile_handles_t *handles, lv_obj_t **wifi_badge,
    lv_obj_t **health_badge,
    panel_dashboard_environment_handles_t *environment_handles);

void panel_dashboard_view_set_health(lv_obj_t *badge,
                                     dashboard_health_t health);
void panel_dashboard_view_set_tile_enabled(
    const panel_dashboard_tile_handles_t *handles, bool enabled);
void panel_dashboard_view_update_tile(
    const panel_dashboard_tile_handles_t *handles, bool is_on,
    const char *action, uint32_t color, bool exceptional);
void panel_dashboard_view_set_tile_reconnecting(
    const panel_dashboard_tile_handles_t *handles, bool reconnecting);
void panel_dashboard_view_update_climate(
    const panel_dashboard_tile_handles_t *handles, bool has_temperature,
    float temperature, bool has_humidity, float humidity,
    const char *fallback, uint32_t color, bool exceptional);
void panel_dashboard_view_set_environment(
    const panel_dashboard_environment_handles_t *handles,
    const panel_dashboard_environment_t *environment);
