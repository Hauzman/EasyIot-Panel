#pragma once

#include "easyiot_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_FEATURE_VISUAL_SWITCH,
    PANEL_FEATURE_VISUAL_LIGHT,
    PANEL_FEATURE_VISUAL_GARDEN_VALVE,
    PANEL_FEATURE_VISUAL_COVER,
    PANEL_FEATURE_VISUAL_CLIMATE_SENSOR,
    PANEL_FEATURE_VISUAL_SENSOR,
} panel_feature_visual_t;

panel_feature_visual_t panel_feature_visual_for(
    const easyiot_feature_t *feature);
bool panel_feature_tile_layout_changed(const easyiot_feature_t *previous,
                                       const easyiot_feature_t *next);

#ifdef __cplusplus
}
#endif
