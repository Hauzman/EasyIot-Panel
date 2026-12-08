#pragma once

#include "lvgl.h"

#define PANEL_SENSOR_GRAPH_SAMPLES 32

typedef struct {
    lv_obj_t *chart;
    lv_chart_series_t *series;
    lv_obj_t *latest;
    lv_obj_t *caption;
    lv_obj_t *maximum;
    lv_obj_t *minimum;
} panel_sensor_graph_view_t;

void panel_sensor_graph_view_create(const char *name, lv_event_cb_t back,
                                    panel_sensor_graph_view_t *view);
void panel_sensor_graph_view_render(const panel_sensor_graph_view_t *view,
                                    const lv_coord_t *samples, size_t count);
