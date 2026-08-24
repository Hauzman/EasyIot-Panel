#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "easyiot_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

size_t dashboard_collect_supported_controls(
    const easyiot_feature_t *features, size_t feature_count,
    easyiot_feature_t *controls, size_t control_capacity);
bool dashboard_identity_matches(const char *left_hardware_id,
                                const char *left_stable_id,
                                const char *right_hardware_id,
                                const char *right_stable_id);

typedef enum {
    DASHBOARD_HEALTH_LIVE,
    DASHBOARD_HEALTH_PARTIAL,
    DASHBOARD_HEALTH_ERROR,
    DASHBOARD_HEALTH_OFFLINE,
} dashboard_health_t;

dashboard_health_t dashboard_health_for_counts(size_t healthy_count,
                                                size_t warning_count,
                                                size_t error_count,
                                                size_t neutral_count);
const char *dashboard_health_text(dashboard_health_t health);

#ifdef __cplusplus
}
#endif
