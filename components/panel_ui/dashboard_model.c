#include "dashboard_model.h"

#include <string.h>

bool dashboard_identity_matches(const char *left_hardware_id,
                                const char *left_stable_id,
                                const char *right_hardware_id,
                                const char *right_stable_id)
{
    return left_hardware_id && left_hardware_id[0] && left_stable_id &&
           left_stable_id[0] && right_hardware_id && right_hardware_id[0] &&
           right_stable_id && right_stable_id[0] &&
           strcmp(left_hardware_id, right_hardware_id) == 0 &&
           strcmp(left_stable_id, right_stable_id) == 0;
}

bool dashboard_control_should_render(bool wifi_online,
                                     bool session_confirmed_offline)
{
    /* A panel-wide Wi-Fi outage cannot prove that any saved board is absent
     * from the selected LAN, so retain every tile and show its truthful state.
     * Once Wi-Fi is online, only a session explicitly reported OFFLINE may be
     * omitted from the main grid. Auth/protocol/reconnect states remain visible. */
    return !wifi_online || !session_confirmed_offline;
}

dashboard_health_t dashboard_health_for_counts(size_t healthy_count,
                                                size_t warning_count,
                                                size_t error_count,
                                                size_t neutral_count)
{
    if (error_count > 0) return DASHBOARD_HEALTH_ERROR;
    if (warning_count > 0) return DASHBOARD_HEALTH_PARTIAL;
    if (healthy_count > 0 && neutral_count == 0) return DASHBOARD_HEALTH_LIVE;
    if (healthy_count > 0) return DASHBOARD_HEALTH_PARTIAL;
    return DASHBOARD_HEALTH_OFFLINE;
}

const char *dashboard_health_text(dashboard_health_t health)
{
    switch (health) {
    case DASHBOARD_HEALTH_LIVE: return "LIVE";
    case DASHBOARD_HEALTH_PARTIAL: return "PARTIAL";
    case DASHBOARD_HEALTH_ERROR: return "ERROR";
    case DASHBOARD_HEALTH_OFFLINE:
    default: return "OFFLINE";
    }
}

bool dashboard_feature_supported(const easyiot_feature_t *feature)
{
    if (!feature) return false;
    if (easyiot_feature_is_climate_sensor(feature)) return true;
    return feature->milestone_binary_control &&
           feature->state_kind == EASYIOT_STATE_NUMBER &&
           (feature->numeric_state == 0 || feature->numeric_state == 100);
}

size_t dashboard_collect_supported_features(
    const easyiot_feature_t *features, size_t feature_count,
    easyiot_feature_t *output, size_t output_capacity)
{
    if (!features || !output || output_capacity == 0) return 0;

    size_t collected = 0;
    for (size_t index = 0;
         index < feature_count && collected < output_capacity; ++index) {
        const easyiot_feature_t *feature = &features[index];
        if (!dashboard_feature_supported(feature)) continue;
        output[collected++] = *feature;
    }
    return collected;
}
