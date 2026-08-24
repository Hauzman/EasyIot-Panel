#include "panel_storage.h"

#include <string.h>

static bool bounded_nonempty(const char *value, size_t capacity)
{
    return value && value[0] && strnlen(value, capacity) < capacity;
}

bool panel_dashboard_contains(const panel_dashboard_registry_t *registry,
                              const char *hardware_id,
                              const char *stable_id)
{
    if (!registry ||
        !bounded_nonempty(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1) ||
        !bounded_nonempty(stable_id, 24))
        return false;
    for (size_t index = 0; index < registry->count; ++index)
        if (strcmp(registry->items[index].hardware_id, hardware_id) == 0 &&
            strcmp(registry->items[index].stable_id, stable_id) == 0)
            return true;
    return false;
}

bool panel_device_management_summary(
    const panel_device_registry_t *devices,
    const panel_dashboard_registry_t *dashboard, const char *hardware_id,
    panel_device_management_summary_t *summary)
{
    if (!devices || !dashboard || !summary ||
        devices->count > PANEL_DEVICE_CREDENTIAL_MAX ||
        dashboard->count > PANEL_DASHBOARD_SELECTION_MAX ||
        !bounded_nonempty(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1))
        return false;
    memset(summary, 0, sizeof(*summary));
    for (size_t index = 0; index < devices->count; ++index)
        if (strcmp(devices->devices[index].hardware_id, hardware_id) == 0) {
            summary->saved = true;
            summary->dashboard_configured =
                devices->devices[index].dashboard_configured;
            break;
        }
    for (size_t index = 0; index < dashboard->count; ++index)
        if (strcmp(dashboard->items[index].hardware_id, hardware_id) == 0)
            ++summary->dashboard_control_count;
    return summary->saved;
}

size_t panel_saved_device_views(
    const panel_device_registry_t *devices,
    const panel_dashboard_registry_t *dashboard,
    panel_saved_device_view_t *views, size_t capacity)
{
    if (!devices || !dashboard || (!views && capacity > 0) ||
        devices->count > PANEL_DEVICE_CREDENTIAL_MAX ||
        dashboard->count > PANEL_DASHBOARD_SELECTION_MAX)
        return 0;
    size_t count = 0;
    for (size_t index = 0; index < devices->count && count < capacity;
         ++index) {
        const panel_device_credentials_t *device = &devices->devices[index];
        if (!bounded_nonempty(device->hardware_id,
                              sizeof(device->hardware_id)) ||
            !bounded_nonempty(device->host, sizeof(device->host)) ||
            !device->port)
            continue;
        panel_saved_device_view_t *view = &views[count++];
        memset(view, 0, sizeof(*view));
        strlcpy(view->hardware_id, device->hardware_id,
                sizeof(view->hardware_id));
        strlcpy(view->display_name, device->display_name,
                sizeof(view->display_name));
        strlcpy(view->host, device->host, sizeof(view->host));
        view->port = device->port;
        view->dashboard_configured = device->dashboard_configured;
        for (size_t item = 0; item < dashboard->count; ++item)
            if (strcmp(dashboard->items[item].hardware_id,
                       device->hardware_id) == 0)
                ++view->dashboard_control_count;
    }
    return count;
}

panel_dashboard_update_result_t panel_dashboard_replace_device(
    const panel_dashboard_registry_t *current, const char *hardware_id,
    const easyiot_feature_t *features, size_t feature_count,
    panel_dashboard_registry_t *updated)
{
    if (!current || !updated || current->count > PANEL_DASHBOARD_SELECTION_MAX ||
        !bounded_nonempty(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1) ||
        (feature_count > 0 && !features))
        return PANEL_DASHBOARD_UPDATE_INVALID;

    panel_dashboard_registry_t next = {0};
    for (size_t index = 0; index < current->count; ++index) {
        if (strcmp(current->items[index].hardware_id, hardware_id) == 0)
            continue;
        if (next.count >= PANEL_DASHBOARD_SELECTION_MAX)
            return PANEL_DASHBOARD_UPDATE_INVALID;
        next.items[next.count++] = current->items[index];
    }
    if (feature_count > PANEL_DASHBOARD_SELECTION_MAX - next.count)
        return PANEL_DASHBOARD_UPDATE_CAPACITY;
    for (size_t index = 0; index < feature_count; ++index) {
        if (!bounded_nonempty(features[index].id, sizeof(features[index].id)))
            return PANEL_DASHBOARD_UPDATE_INVALID;
        for (size_t earlier = 0; earlier < index; ++earlier)
            if (strcmp(features[earlier].id, features[index].id) == 0)
                return PANEL_DASHBOARD_UPDATE_INVALID;
        panel_dashboard_selection_t *item = &next.items[next.count++];
        strlcpy(item->hardware_id, hardware_id, sizeof(item->hardware_id));
        strlcpy(item->stable_id, features[index].id, sizeof(item->stable_id));
    }
    *updated = next;
    return PANEL_DASHBOARD_UPDATE_OK;
}
