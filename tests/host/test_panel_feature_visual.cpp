#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "panel_feature_visual.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static easyiot_feature_t feature(const char *family, const char *driver,
                                 easyiot_feature_kind_t kind)
{
    easyiot_feature_t value{};
    std::snprintf(value.family, sizeof(value.family), "%s", family);
    std::snprintf(value.driver, sizeof(value.driver), "%s", driver);
    value.kind = kind;
    return value;
}

int main()
{
    auto light = feature("LIGHT", "LIGHT_PUSH", EASYIOT_FEATURE_ACTUATOR);
    require(panel_feature_visual_for(&light) == PANEL_FEATURE_VISUAL_LIGHT,
            "verified light metadata must use the light visual");

    auto legacy_light =
        feature("LIGTH", "LIGHT_LATCH", EASYIOT_FEATURE_ACTUATOR);
    require(panel_feature_visual_for(&legacy_light) ==
                PANEL_FEATURE_VISUAL_LIGHT,
            "legacy serialized LIGTH family must remain compatible");

    auto valve =
        feature("GARDEN", "GARDEN_VALVE", EASYIOT_FEATURE_ACTUATOR);
    require(panel_feature_visual_for(&valve) ==
                PANEL_FEATURE_VISUAL_GARDEN_VALVE,
            "garden valve metadata must use the water visual");

    auto cover =
        feature("CLIMATE", "COVER_DUAL_PUSH", EASYIOT_FEATURE_ACTUATOR);
    require(panel_feature_visual_for(&cover) == PANEL_FEATURE_VISUAL_COVER,
            "cover drivers must use the cover visual");

    auto sensor = feature("CLIMATE", "DHT_22", EASYIOT_FEATURE_SENSOR);
    require(panel_feature_visual_for(&sensor) ==
                PANEL_FEATURE_VISUAL_CLIMATE_SENSOR,
            "verified climate sensors must use the temperature visual");

    auto generic_sensor =
        feature("CUSTOM", "TEMPERATURE", EASYIOT_FEATURE_SENSOR);
    require(panel_feature_visual_for(&generic_sensor) ==
                PANEL_FEATURE_VISUAL_SENSOR,
            "unknown sensors must retain the generic read-only visual");

    auto custom =
        feature("CUSTOM", "CUSTOM_DRIVER", EASYIOT_FEATURE_ACTUATOR);
    std::snprintf(custom.name, sizeof(custom.name), "Garden Light");
    require(panel_feature_visual_for(&custom) == PANEL_FEATURE_VISUAL_SWITCH,
            "unknown actuators must not infer semantics from their name");
    require(panel_feature_visual_for(nullptr) == PANEL_FEATURE_VISUAL_SWITCH,
            "missing metadata must fail closed to the generic switch visual");
    return 0;
}
