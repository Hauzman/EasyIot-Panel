#include "panel_storage.h"

#include <string.h>

static bool bounded_nonempty(const char *value, size_t capacity)
{
    return value && value[0] && strnlen(value, capacity) < capacity;
}

static bool bounded_text(const char *value, size_t capacity)
{
    return value && strnlen(value, capacity) < capacity;
}

static bool device_registry_valid(const panel_device_registry_t *registry)
{
    if (!registry || registry->count > PANEL_DEVICE_CREDENTIAL_MAX)
        return false;
    for (size_t index = 0; index < registry->count; ++index) {
        const panel_device_credentials_t *device = &registry->devices[index];
        if (!bounded_nonempty(device->hardware_id,
                              sizeof(device->hardware_id)) ||
            !bounded_text(device->display_name, sizeof(device->display_name)) ||
            !bounded_text(device->host, sizeof(device->host)) ||
            !bounded_text(device->firmware, sizeof(device->firmware)) ||
            (device->host[0] && device->port == 0) ||
            !bounded_text(device->username, sizeof(device->username)) ||
            !bounded_text(device->password, sizeof(device->password)) ||
            (device->password[0] && !device->username[0]))
            return false;
        for (size_t earlier = 0; earlier < index; ++earlier)
            if (strcmp(device->hardware_id,
                       registry->devices[earlier].hardware_id) == 0)
                return false;
    }
    return true;
}

static bool dashboard_registry_valid(
    const panel_dashboard_registry_t *registry)
{
    if (!registry || registry->count > PANEL_DASHBOARD_SELECTION_MAX)
        return false;
    bool occupied[PANEL_DASHBOARD_SELECTION_MAX] = {false};
    for (size_t index = 0; index < registry->count; ++index) {
        const panel_dashboard_selection_t *item = &registry->items[index];
        if (!bounded_nonempty(item->hardware_id,
                              sizeof(item->hardware_id)) ||
            !bounded_nonempty(item->stable_id, sizeof(item->stable_id)))
            return false;
        if (item->presentation_verified) {
            easyiot_feature_t feature = {0};
            if (!panel_dashboard_selection_feature(item, &feature))
                return false;
        } else if (item->display_name[0] || item->family[0] ||
                   item->driver[0] ||
                   item->kind != EASYIOT_FEATURE_UNKNOWN ||
                   item->milestone_binary_control) {
            return false;
        }
        if (item->slot == 0 || item->slot > PANEL_DASHBOARD_SELECTION_MAX ||
            occupied[item->slot - 1])
            return false;
        occupied[item->slot - 1] = true;
        for (size_t earlier = 0; earlier < index; ++earlier)
            if (strcmp(item->hardware_id,
                       registry->items[earlier].hardware_id) == 0 &&
                strcmp(item->stable_id,
                       registry->items[earlier].stable_id) == 0)
                return false;
    }
    return true;
}

static void dashboard_sort_by_slot(panel_dashboard_registry_t *registry)
{
    for (size_t index = 1; index < registry->count; ++index) {
        panel_dashboard_selection_t moved = registry->items[index];
        size_t target = index;
        while (target > 0 &&
               registry->items[target - 1].slot > moved.slot) {
            registry->items[target] = registry->items[target - 1];
            --target;
        }
        registry->items[target] = moved;
    }
}

bool panel_dashboard_normalize_slots(panel_dashboard_registry_t *registry)
{
    if (!registry || registry->count > PANEL_DASHBOARD_SELECTION_MAX)
        return false;
    bool occupied[PANEL_DASHBOARD_SELECTION_MAX] = {false};
    for (size_t index = 0; index < registry->count; ++index) {
        const uint8_t slot = registry->items[index].slot;
        if (slot > PANEL_DASHBOARD_SELECTION_MAX ||
            (slot > 0 && occupied[slot - 1]))
            return false;
        if (slot > 0) occupied[slot - 1] = true;
    }
    size_t free_slot = 0;
    for (size_t index = 0; index < registry->count; ++index) {
        if (registry->items[index].slot > 0) continue;
        while (free_slot < PANEL_DASHBOARD_SELECTION_MAX &&
               occupied[free_slot])
            ++free_slot;
        if (free_slot >= PANEL_DASHBOARD_SELECTION_MAX) return false;
        registry->items[index].slot = (uint8_t)(free_slot + 1);
        occupied[free_slot] = true;
    }
    dashboard_sort_by_slot(registry);
    return dashboard_registry_valid(registry);
}

static uint8_t dashboard_first_free_slot(
    const panel_dashboard_registry_t *registry)
{
    bool occupied[PANEL_DASHBOARD_SELECTION_MAX] = {false};
    for (size_t index = 0; index < registry->count; ++index) {
        const uint8_t slot = registry->items[index].slot;
        if (slot > 0 && slot <= PANEL_DASHBOARD_SELECTION_MAX)
            occupied[slot - 1] = true;
    }
    for (size_t slot = 0; slot < PANEL_DASHBOARD_SELECTION_MAX; ++slot)
        if (!occupied[slot]) return (uint8_t)(slot + 1);
    return 0;
}

static bool feature_presentation_valid(const easyiot_feature_t *feature)
{
    if (!feature ||
        !bounded_nonempty(feature->id, sizeof(feature->id)) ||
        !bounded_nonempty(feature->name, sizeof(feature->name)) ||
        !bounded_text(feature->family, sizeof(feature->family)) ||
        !bounded_text(feature->driver, sizeof(feature->driver)))
        return false;
    if (feature->kind == EASYIOT_FEATURE_ACTUATOR)
        return feature->milestone_binary_control &&
               feature->state_kind == EASYIOT_STATE_NUMBER &&
               (feature->numeric_state == 0 ||
                feature->numeric_state == 100);
    return !feature->milestone_binary_control &&
           easyiot_feature_is_climate_sensor(feature);
}

static bool cache_feature_presentation(panel_dashboard_selection_t *selection,
                                       const easyiot_feature_t *feature)
{
    if (!selection || !feature_presentation_valid(feature) ||
        strcmp(selection->stable_id, feature->id) != 0)
        return false;
    strlcpy(selection->display_name, feature->name,
            sizeof(selection->display_name));
    strlcpy(selection->family, feature->family, sizeof(selection->family));
    strlcpy(selection->driver, feature->driver, sizeof(selection->driver));
    selection->kind = feature->kind;
    selection->milestone_binary_control =
        feature->milestone_binary_control;
    selection->presentation_verified = true;
    return true;
}

bool panel_dashboard_selection_feature(
    const panel_dashboard_selection_t *selection,
    easyiot_feature_t *feature)
{
    if (!selection || !feature || !selection->presentation_verified ||
        !bounded_nonempty(selection->stable_id,
                          sizeof(selection->stable_id)) ||
        !bounded_nonempty(selection->display_name,
                          sizeof(selection->display_name)) ||
        !bounded_text(selection->family, sizeof(selection->family)) ||
        !bounded_text(selection->driver, sizeof(selection->driver)) ||
        (selection->kind != EASYIOT_FEATURE_ACTUATOR &&
         selection->kind != EASYIOT_FEATURE_SENSOR) ||
        (selection->kind == EASYIOT_FEATURE_SENSOR &&
         selection->milestone_binary_control) ||
        (selection->kind == EASYIOT_FEATURE_ACTUATOR &&
         !selection->milestone_binary_control))
        return false;
    memset(feature, 0, sizeof(*feature));
    strlcpy(feature->id, selection->stable_id, sizeof(feature->id));
    strlcpy(feature->name, selection->display_name, sizeof(feature->name));
    strlcpy(feature->family, selection->family, sizeof(feature->family));
    strlcpy(feature->driver, selection->driver, sizeof(feature->driver));
    feature->kind = selection->kind;
    feature->milestone_binary_control =
        selection->milestone_binary_control;
    if (feature->milestone_binary_control) {
        feature->state_kind = EASYIOT_STATE_NUMBER;
        feature->numeric_state = 0;
    }
    if (!feature_presentation_valid(feature)) {
        memset(feature, 0, sizeof(*feature));
        return false;
    }
    return true;
}

bool panel_dashboard_refresh_presentations(
    const panel_dashboard_registry_t *current, const char *hardware_id,
    const easyiot_feature_t *features, size_t feature_count,
    panel_dashboard_registry_t *updated, bool *changed)
{
    if (!current || !updated || !changed ||
        current->count > PANEL_DASHBOARD_SELECTION_MAX ||
        !bounded_nonempty(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1) ||
        (feature_count > 0 && !features))
        return false;
    *updated = *current;
    *changed = false;
    for (size_t item_index = 0; item_index < updated->count; ++item_index) {
        panel_dashboard_selection_t *item = &updated->items[item_index];
        if (strcmp(item->hardware_id, hardware_id) != 0) continue;
        for (size_t feature_index = 0; feature_index < feature_count;
             ++feature_index) {
            const easyiot_feature_t *feature = &features[feature_index];
            if (strcmp(item->stable_id, feature->id) != 0) continue;
            panel_dashboard_selection_t refreshed = *item;
            if (!cache_feature_presentation(&refreshed, feature)) return false;
            if (!item->presentation_verified ||
                strcmp(item->display_name, refreshed.display_name) != 0 ||
                strcmp(item->family, refreshed.family) != 0 ||
                strcmp(item->driver, refreshed.driver) != 0 ||
                item->kind != refreshed.kind ||
                item->milestone_binary_control !=
                    refreshed.milestone_binary_control) {
                *item = refreshed;
                *changed = true;
            }
            break;
        }
    }
    return true;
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
            break;
        }
    for (size_t index = 0; index < dashboard->count; ++index)
        if (strcmp(dashboard->items[index].hardware_id, hardware_id) == 0)
            ++summary->dashboard_control_count;
    summary->dashboard_configured = summary->dashboard_control_count > 0;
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
        strlcpy(view->firmware, device->firmware, sizeof(view->firmware));
        view->port = device->port;
        for (size_t item = 0; item < dashboard->count; ++item)
            if (strcmp(dashboard->items[item].hardware_id,
                       device->hardware_id) == 0)
                ++view->dashboard_control_count;
        view->dashboard_configured = view->dashboard_control_count > 0;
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

    panel_dashboard_registry_t normalized = *current;
    if (!panel_dashboard_normalize_slots(&normalized))
        return PANEL_DASHBOARD_UPDATE_INVALID;
    panel_dashboard_registry_t next = {0};
    for (size_t index = 0; index < normalized.count; ++index) {
        if (strcmp(normalized.items[index].hardware_id, hardware_id) == 0)
            continue;
        if (next.count >= PANEL_DASHBOARD_SELECTION_MAX)
            return PANEL_DASHBOARD_UPDATE_INVALID;
        next.items[next.count++] = normalized.items[index];
    }
    if (feature_count > PANEL_DASHBOARD_SELECTION_MAX - next.count)
        return PANEL_DASHBOARD_UPDATE_CAPACITY;
    for (size_t index = 0; index < feature_count; ++index) {
        if (!bounded_nonempty(features[index].id, sizeof(features[index].id)))
            return PANEL_DASHBOARD_UPDATE_INVALID;
        for (size_t earlier = 0; earlier < index; ++earlier)
            if (strcmp(features[earlier].id, features[index].id) == 0)
                return PANEL_DASHBOARD_UPDATE_INVALID;
        uint8_t preferred_slot = 0;
        for (size_t old = 0; old < normalized.count; ++old)
            if (strcmp(normalized.items[old].hardware_id, hardware_id) == 0 &&
                strcmp(normalized.items[old].stable_id,
                       features[index].id) == 0) {
                preferred_slot = normalized.items[old].slot;
                break;
            }
        bool preferred_free = preferred_slot > 0;
        for (size_t kept = 0; preferred_free && kept < next.count; ++kept)
            if (next.items[kept].slot == preferred_slot)
                preferred_free = false;
        panel_dashboard_selection_t *item = &next.items[next.count++];
        strlcpy(item->hardware_id, hardware_id, sizeof(item->hardware_id));
        strlcpy(item->stable_id, features[index].id, sizeof(item->stable_id));
        if (!cache_feature_presentation(item, &features[index]))
            return PANEL_DASHBOARD_UPDATE_INVALID;
        item->slot = preferred_free ? preferred_slot
                                    : dashboard_first_free_slot(&next);
        if (!item->slot) return PANEL_DASHBOARD_UPDATE_CAPACITY;
    }
    dashboard_sort_by_slot(&next);
    *updated = next;
    return PANEL_DASHBOARD_UPDATE_OK;
}

panel_dashboard_update_result_t panel_dashboard_reorder(
    const panel_dashboard_registry_t *current,
    const panel_dashboard_order_item_t *order, size_t order_count,
    panel_dashboard_registry_t *updated)
{
    if (!current || !updated || current->count > PANEL_DASHBOARD_SELECTION_MAX ||
        order_count != current->count || (order_count > 0 && !order))
        return PANEL_DASHBOARD_UPDATE_INVALID;

    panel_dashboard_registry_t normalized = *current;
    if (!panel_dashboard_normalize_slots(&normalized))
        return PANEL_DASHBOARD_UPDATE_INVALID;
    panel_dashboard_registry_t reordered = {0};
    bool consumed[PANEL_DASHBOARD_SELECTION_MAX] = {false};
    bool occupied[PANEL_DASHBOARD_SELECTION_MAX] = {false};
    for (size_t target = 0; target < order_count; ++target) {
        if (!bounded_nonempty(order[target].hardware_id,
                              sizeof(order[target].hardware_id)) ||
            !bounded_nonempty(order[target].stable_id,
                              sizeof(order[target].stable_id)) ||
            order[target].slot == 0 ||
            order[target].slot > PANEL_DASHBOARD_SELECTION_MAX ||
            occupied[order[target].slot - 1])
            return PANEL_DASHBOARD_UPDATE_INVALID;
        occupied[order[target].slot - 1] = true;
        size_t source = normalized.count;
        for (size_t candidate = 0; candidate < normalized.count; ++candidate) {
            if (!consumed[candidate] &&
                strcmp(normalized.items[candidate].hardware_id,
                       order[target].hardware_id) == 0 &&
                strcmp(normalized.items[candidate].stable_id,
                       order[target].stable_id) == 0) {
                source = candidate;
                break;
            }
        }
        if (source == normalized.count) return PANEL_DASHBOARD_UPDATE_INVALID;
        consumed[source] = true;
        reordered.items[reordered.count] = normalized.items[source];
        reordered.items[reordered.count++].slot = order[target].slot;
    }
    dashboard_sort_by_slot(&reordered);
    *updated = reordered;
    return PANEL_DASHBOARD_UPDATE_OK;
}

bool panel_dashboard_profile_store_valid(
    const panel_dashboard_profile_store_t *store)
{
    if (!store || store->count > PANEL_DASHBOARD_PROFILE_MAX ||
        !dashboard_registry_valid(&store->unassigned))
        return false;
    for (size_t index = 0; index < store->count; ++index) {
        if (!store->profiles[index].network_id ||
            !dashboard_registry_valid(&store->profiles[index].dashboard))
            return false;
        for (size_t earlier = 0; earlier < index; ++earlier)
            if (store->profiles[earlier].network_id ==
                store->profiles[index].network_id)
                return false;
    }
    return true;
}

bool panel_dashboard_profile_get(const panel_dashboard_profile_store_t *store,
                                 uint64_t network_id,
                                 panel_dashboard_registry_t *dashboard)
{
    if (!dashboard || !network_id ||
        !panel_dashboard_profile_store_valid(store))
        return false;
    memset(dashboard, 0, sizeof(*dashboard));
    for (size_t index = 0; index < store->count; ++index)
        if (store->profiles[index].network_id == network_id) {
            *dashboard = store->profiles[index].dashboard;
            break;
        }
    return true;
}

bool panel_device_registry_remove(
    const panel_device_registry_t *current, const char *hardware_id,
    panel_device_registry_t *updated, bool *removed)
{
    if (!updated || !removed ||
        !bounded_nonempty(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1) ||
        !device_registry_valid(current))
        return false;
    *updated = *current;
    *removed = false;
    for (size_t index = 0; index < updated->count; ++index) {
        if (strcmp(updated->devices[index].hardware_id, hardware_id) != 0)
            continue;
        if (index + 1 < updated->count)
            memmove(&updated->devices[index], &updated->devices[index + 1],
                    (updated->count - index - 1) *
                        sizeof(updated->devices[0]));
        --updated->count;
        memset(&updated->devices[updated->count], 0,
               sizeof(updated->devices[updated->count]));
        *removed = true;
        break;
    }
    return true;
}

static bool dashboard_remove_device(panel_dashboard_registry_t *dashboard,
                                    const char *hardware_id)
{
    size_t write = 0;
    bool removed = false;
    for (size_t index = 0; index < dashboard->count; ++index) {
        if (strcmp(dashboard->items[index].hardware_id, hardware_id) == 0) {
            removed = true;
            continue;
        }
        if (write != index) dashboard->items[write] = dashboard->items[index];
        ++write;
    }
    for (size_t index = write; index < dashboard->count; ++index)
        memset(&dashboard->items[index], 0, sizeof(dashboard->items[index]));
    dashboard->count = write;
    dashboard_sort_by_slot(dashboard);
    return removed;
}

bool panel_dashboard_profile_remove_device(
    const panel_dashboard_profile_store_t *current, const char *hardware_id,
    panel_dashboard_profile_store_t *updated, bool *removed)
{
    if (!updated || !removed ||
        !bounded_nonempty(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1) ||
        !panel_dashboard_profile_store_valid(current))
        return false;
    *updated = *current;
    *removed = dashboard_remove_device(&updated->unassigned, hardware_id);
    size_t write = 0;
    for (size_t index = 0; index < updated->count; ++index) {
        panel_dashboard_profile_t profile = updated->profiles[index];
        if (dashboard_remove_device(&profile.dashboard, hardware_id))
            *removed = true;
        if (profile.dashboard.count == 0) continue;
        updated->profiles[write++] = profile;
    }
    for (size_t index = write; index < updated->count; ++index)
        memset(&updated->profiles[index], 0, sizeof(updated->profiles[index]));
    updated->count = write;
    return panel_dashboard_profile_store_valid(updated);
}

panel_dashboard_update_result_t panel_dashboard_profile_set(
    const panel_dashboard_profile_store_t *current, uint64_t network_id,
    const panel_dashboard_registry_t *dashboard,
    panel_dashboard_profile_store_t *updated)
{
    if (!updated || !network_id ||
        !panel_dashboard_profile_store_valid(current) ||
        !dashboard_registry_valid(dashboard))
        return PANEL_DASHBOARD_UPDATE_INVALID;

    *updated = *current;
    size_t target = updated->count;
    for (size_t index = 0; index < updated->count; ++index)
        if (updated->profiles[index].network_id == network_id) {
            target = index;
            break;
        }

    if (dashboard->count == 0) {
        if (target < updated->count) {
            if (target + 1 < updated->count)
                memmove(&updated->profiles[target],
                        &updated->profiles[target + 1],
                        (updated->count - target - 1) *
                            sizeof(updated->profiles[0]));
            --updated->count;
            memset(&updated->profiles[updated->count], 0,
                   sizeof(updated->profiles[updated->count]));
        }
        return PANEL_DASHBOARD_UPDATE_OK;
    }

    if (target == updated->count) {
        if (updated->count >= PANEL_DASHBOARD_PROFILE_MAX)
            return PANEL_DASHBOARD_UPDATE_CAPACITY;
        ++updated->count;
    }
    updated->profiles[target].network_id = network_id;
    updated->profiles[target].dashboard = *dashboard;
    return PANEL_DASHBOARD_UPDATE_OK;
}

panel_dashboard_update_result_t panel_dashboard_profile_claim_device(
    const panel_dashboard_profile_store_t *current, uint64_t network_id,
    const char *hardware_id, panel_dashboard_profile_store_t *updated,
    bool *changed)
{
    if (!updated || !changed || !network_id ||
        !bounded_nonempty(hardware_id, PANEL_DEVICE_HARDWARE_ID_MAX + 1) ||
        !panel_dashboard_profile_store_valid(current))
        return PANEL_DASHBOARD_UPDATE_INVALID;
    *changed = false;

    const panel_dashboard_registry_t *active = NULL;
    for (size_t index = 0; index < current->count; ++index)
        if (current->profiles[index].network_id == network_id) {
            active = &current->profiles[index].dashboard;
            break;
        }
    size_t additions = 0;
    bool found = false;
    for (size_t index = 0; index < current->unassigned.count; ++index) {
        const panel_dashboard_selection_t *item =
            &current->unassigned.items[index];
        if (strcmp(item->hardware_id, hardware_id) != 0) continue;
        found = true;
        if (!active || !panel_dashboard_contains(active, item->hardware_id,
                                                 item->stable_id))
            ++additions;
    }
    if (!found) {
        *updated = *current;
        return PANEL_DASHBOARD_UPDATE_OK;
    }
    const size_t active_count = active ? active->count : 0;
    if (additions > PANEL_DASHBOARD_SELECTION_MAX - active_count ||
        (!active && current->count >= PANEL_DASHBOARD_PROFILE_MAX))
        return PANEL_DASHBOARD_UPDATE_CAPACITY;

    *updated = *current;
    size_t target = updated->count;
    for (size_t index = 0; index < updated->count; ++index)
        if (updated->profiles[index].network_id == network_id) {
            target = index;
            break;
        }
    if (target == updated->count) {
        updated->profiles[target].network_id = network_id;
        ++updated->count;
    }
    panel_dashboard_registry_t *destination =
        &updated->profiles[target].dashboard;
    size_t write = 0;
    for (size_t index = 0; index < updated->unassigned.count; ++index) {
        const panel_dashboard_selection_t item =
            updated->unassigned.items[index];
        if (strcmp(item.hardware_id, hardware_id) == 0) {
            if (!panel_dashboard_contains(destination, item.hardware_id,
                                          item.stable_id)) {
                panel_dashboard_selection_t claimed = item;
                bool slot_free = claimed.slot > 0;
                for (size_t existing = 0;
                     slot_free && existing < destination->count; ++existing)
                    if (destination->items[existing].slot == claimed.slot)
                        slot_free = false;
                if (!slot_free)
                    claimed.slot = dashboard_first_free_slot(destination);
                if (!claimed.slot) return PANEL_DASHBOARD_UPDATE_CAPACITY;
                destination->items[destination->count++] = claimed;
            }
        } else {
            updated->unassigned.items[write++] = item;
        }
    }
    for (size_t index = write; index < updated->unassigned.count; ++index)
        memset(&updated->unassigned.items[index], 0,
               sizeof(updated->unassigned.items[index]));
    updated->unassigned.count = write;
    dashboard_sort_by_slot(&updated->unassigned);
    dashboard_sort_by_slot(destination);
    *changed = true;
    return PANEL_DASHBOARD_UPDATE_OK;
}
