#include "panel_feature_visual.h"

#include <string.h>

static bool starts_with(const char *value, const char *prefix)
{
    return value && prefix &&
           strncmp(value, prefix, strlen(prefix)) == 0;
}

panel_feature_visual_t panel_feature_visual_for(
    const easyiot_feature_t *feature)
{
    if (!feature) return PANEL_FEATURE_VISUAL_SWITCH;

    if (strcmp(feature->driver, "GARDEN_VALVE") == 0 ||
        strcmp(feature->family, "GARDEN") == 0)
        return PANEL_FEATURE_VISUAL_GARDEN_VALVE;
    if (starts_with(feature->driver, "LIGHT_") ||
        strcmp(feature->family, "LIGHT") == 0 ||
        strcmp(feature->family, "LIGTH") == 0)
        return PANEL_FEATURE_VISUAL_LIGHT;
    if (starts_with(feature->driver, "COVER_"))
        return PANEL_FEATURE_VISUAL_COVER;
    if (easyiot_feature_is_climate_sensor(feature))
        return PANEL_FEATURE_VISUAL_CLIMATE_SENSOR;
    if (feature->kind == EASYIOT_FEATURE_SENSOR)
        return PANEL_FEATURE_VISUAL_SENSOR;
    return PANEL_FEATURE_VISUAL_SWITCH;
}

bool panel_feature_tile_layout_changed(const easyiot_feature_t *previous,
                                       const easyiot_feature_t *next)
{
    return strcmp(previous->name, next->name) != 0 ||
           previous->milestone_binary_control != next->milestone_binary_control ||
           panel_feature_visual_for(previous) != panel_feature_visual_for(next);
}
