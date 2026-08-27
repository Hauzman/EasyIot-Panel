#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "easyiot_session.h"
#include "panel_storage.h"

static_assert(EASYIOT_SESSION_ACTIVE_MAX == PANEL_DEVICE_CREDENTIAL_MAX,
              "runtime session capacity must cover every saved board");

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static easyiot_feature_t feature(const char *id, const char *name = "Switch")
{
    easyiot_feature_t value{};
    std::strncpy(value.id, id, sizeof(value.id) - 1);
    std::strncpy(value.name, name, sizeof(value.name) - 1);
    std::strncpy(value.family, "SWITCH", sizeof(value.family) - 1);
    value.kind = EASYIOT_FEATURE_ACTUATOR;
    value.state_kind = EASYIOT_STATE_NUMBER;
    value.milestone_binary_control = true;
    return value;
}

static easyiot_feature_t climate_feature(const char *id, const char *driver)
{
    easyiot_feature_t value{};
    std::strncpy(value.id, id, sizeof(value.id) - 1);
    std::strncpy(value.name, "Climate", sizeof(value.name) - 1);
    std::strncpy(value.family, "CLIMATE", sizeof(value.family) - 1);
    std::strncpy(value.driver, driver, sizeof(value.driver) - 1);
    value.kind = EASYIOT_FEATURE_SENSOR;
    return value;
}

static bool contains_bytes(const void *memory, size_t memory_size,
                           const char *needle)
{
    const auto *bytes = static_cast<const unsigned char *>(memory);
    const size_t needle_size = std::strlen(needle);
    if (!needle_size || needle_size > memory_size) return false;
    for (size_t offset = 0; offset <= memory_size - needle_size; ++offset)
        if (std::memcmp(bytes + offset, needle, needle_size) == 0) return true;
    return false;
}

int main()
{
    panel_dashboard_registry_t current{};
    easyiot_feature_t first[] = {feature("out-1"), feature("out-2")};
    panel_dashboard_registry_t updated{};
    require(panel_dashboard_replace_device(&current, "board-a", first, 2,
                                           &updated) ==
                PANEL_DASHBOARD_UPDATE_OK,
            "first device selection must be accepted");
    require(updated.count == 2 &&
                panel_dashboard_contains(&updated, "board-a", "out-1") &&
                updated.items[0].slot == 1 && updated.items[1].slot == 2,
            "selection must preserve composite keys");
    easyiot_feature_t cached{};
    require(updated.items[0].presentation_verified &&
                panel_dashboard_selection_feature(&updated.items[0],
                                                   &cached) &&
                std::strcmp(cached.id, "out-1") == 0 &&
                std::strcmp(cached.name, "Switch") == 0 &&
                cached.milestone_binary_control,
            "saved selections must retain verified credential-free presentation");
    require(!panel_dashboard_contains(&updated, "board-b", "out-1"),
            "same stable ID on another board must remain distinct");

    easyiot_feature_t second[] = {feature("out-1")};
    panel_dashboard_registry_t two_devices{};
    require(panel_dashboard_replace_device(&updated, "board-b", second, 1,
                                           &two_devices) ==
                PANEL_DASHBOARD_UPDATE_OK &&
                two_devices.count == 3,
            "a second board may use the same stable ID");

    panel_dashboard_order_item_t reversed_order[3]{};
    std::strcpy(reversed_order[0].hardware_id, "board-b");
    std::strcpy(reversed_order[0].stable_id, "out-1");
    reversed_order[0].slot = 1;
    std::strcpy(reversed_order[1].hardware_id, "board-a");
    std::strcpy(reversed_order[1].stable_id, "out-2");
    reversed_order[1].slot = 2;
    std::strcpy(reversed_order[2].hardware_id, "board-a");
    std::strcpy(reversed_order[2].stable_id, "out-1");
    reversed_order[2].slot = 3;
    panel_dashboard_registry_t reordered{};
    require(panel_dashboard_reorder(&two_devices, reversed_order, 3,
                                    &reordered) ==
                PANEL_DASHBOARD_UPDATE_OK &&
                std::strcmp(reordered.items[0].hardware_id, "board-b") == 0 &&
                std::strcmp(reordered.items[1].stable_id, "out-2") == 0 &&
                std::strcmp(reordered.items[2].stable_id, "out-1") == 0,
            "reorder must preserve the requested composite-key order");
    require(std::strcmp(reordered.items[0].display_name, "Switch") == 0,
            "reorder must preserve verified presentation metadata");
    panel_dashboard_order_item_t spaced_order[3] = {
        reversed_order[0], reversed_order[1], reversed_order[2]};
    spaced_order[0].slot = 9;
    spaced_order[1].slot = 5;
    spaced_order[2].slot = 1;
    require(panel_dashboard_reorder(&two_devices, spaced_order, 3,
                                    &reordered) ==
                PANEL_DASHBOARD_UPDATE_OK &&
                reordered.items[0].slot == 1 &&
                std::strcmp(reordered.items[0].stable_id, "out-1") == 0 &&
                reordered.items[1].slot == 5 &&
                reordered.items[2].slot == 9,
            "reorder must preserve intentional gaps across all nine cells");
    panel_dashboard_order_item_t duplicate_slot_order[3] = {
        reversed_order[0], reversed_order[1], reversed_order[2]};
    duplicate_slot_order[1].slot = 1;
    require(panel_dashboard_reorder(&two_devices, duplicate_slot_order, 3,
                                    &reordered) ==
                PANEL_DASHBOARD_UPDATE_INVALID,
            "two controls must never occupy the same fixed cell");
    panel_dashboard_order_item_t duplicate_order[3] = {
        reversed_order[0], reversed_order[0], reversed_order[2]};
    require(panel_dashboard_reorder(&two_devices, duplicate_order, 3,
                                    &reordered) ==
                PANEL_DASHBOARD_UPDATE_INVALID,
            "duplicate order keys must fail closed");
    require(panel_dashboard_reorder(&two_devices, reversed_order, 2,
                                    &reordered) ==
                PANEL_DASHBOARD_UPDATE_INVALID,
            "partial order must never drop dashboard controls");

    panel_dashboard_registry_t legacy_slots = two_devices;
    legacy_slots.items[0].slot = 0;
    legacy_slots.items[1].slot = 7;
    legacy_slots.items[2].slot = 0;
    require(panel_dashboard_normalize_slots(&legacy_slots) &&
                legacy_slots.items[0].slot == 1 &&
                legacy_slots.items[1].slot == 2 &&
                legacy_slots.items[2].slot == 7,
            "legacy compact records must fill free cells without moving an explicit slot");
    legacy_slots.items[0].slot = 7;
    require(!panel_dashboard_normalize_slots(&legacy_slots),
            "corrupt duplicate stored slots must fail closed");

    easyiot_feature_t replacement[] = {feature("out-3")};
    panel_dashboard_registry_t replaced{};
    require(panel_dashboard_replace_device(&two_devices, "board-a",
                                           replacement, 1, &replaced) ==
                PANEL_DASHBOARD_UPDATE_OK,
            "one board selection must be replaceable");
    require(replaced.count == 2 &&
                panel_dashboard_contains(&replaced, "board-b", "out-1") &&
                panel_dashboard_contains(&replaced, "board-a", "out-3") &&
                !panel_dashboard_contains(&replaced, "board-a", "out-1"),
            "replacement must preserve other boards and remove stale keys");
    require(replaced.items[0].slot == 1 && replaced.items[1].slot == 3,
            "new selections must use the first free cell without moving another board");

    panel_dashboard_registry_t removed{};
    require(panel_dashboard_replace_device(&replaced, "board-a", nullptr, 0,
                                           &removed) ==
                PANEL_DASHBOARD_UPDATE_OK &&
                removed.count == 1,
            "an explicit empty selection must remove only that board");

    easyiot_feature_t duplicate[] = {feature("same"), feature("same")};
    require(panel_dashboard_replace_device(&current, "board-a", duplicate, 2,
                                           &updated) ==
                PANEL_DASHBOARD_UPDATE_INVALID,
            "duplicate stable IDs must fail closed");

    easyiot_feature_t too_many[PANEL_DASHBOARD_SELECTION_MAX + 1]{};
    for (size_t index = 0; index < PANEL_DASHBOARD_SELECTION_MAX + 1; ++index) {
        char id[24];
        std::snprintf(id, sizeof(id), "out-%u", (unsigned)index);
        too_many[index] = feature(id);
    }
    require(panel_dashboard_replace_device(
                &current, "board-a", too_many,
                PANEL_DASHBOARD_SELECTION_MAX + 1, &updated) ==
                PANEL_DASHBOARD_UPDATE_CAPACITY,
            "global dashboard capacity must be explicit");

    easyiot_feature_t renamed[] = {feature("out-1", "Desk lamp"),
                                   feature("out-2", "Fan")};
    panel_dashboard_registry_t refreshed{};
    bool presentation_changed = false;
    require(panel_dashboard_refresh_presentations(
                &updated, "board-a", renamed, 2, &refreshed,
                &presentation_changed) &&
                presentation_changed &&
                std::strcmp(refreshed.items[0].display_name,
                            "Desk lamp") == 0,
            "authenticated metadata must refresh cached presentation by stable ID");
    presentation_changed = true;
    require(panel_dashboard_refresh_presentations(
                &refreshed, "board-a", renamed, 2, &updated,
                &presentation_changed) &&
                !presentation_changed,
            "unchanged metadata must not request another persistence write");

    panel_dashboard_selection_t legacy_identity{};
    std::strncpy(legacy_identity.hardware_id, "board-a",
                 sizeof(legacy_identity.hardware_id) - 1);
    std::strncpy(legacy_identity.stable_id, "out-1",
                 sizeof(legacy_identity.stable_id) - 1);
    require(!panel_dashboard_selection_feature(&legacy_identity, &cached),
            "identity-only migration must not invent a visible feature name");

    panel_dashboard_selection_t corrupt_sensor{};
    std::strncpy(corrupt_sensor.hardware_id, "board-a",
                 sizeof(corrupt_sensor.hardware_id) - 1);
    std::strncpy(corrupt_sensor.stable_id, "sensor-corrupt",
                 sizeof(corrupt_sensor.stable_id) - 1);
    std::strncpy(corrupt_sensor.display_name, "Unknown sensor",
                 sizeof(corrupt_sensor.display_name) - 1);
    std::strncpy(corrupt_sensor.family, "CLIMATE",
                 sizeof(corrupt_sensor.family) - 1);
    std::strncpy(corrupt_sensor.driver, "UNKNOWN",
                 sizeof(corrupt_sensor.driver) - 1);
    corrupt_sensor.kind = EASYIOT_FEATURE_SENSOR;
    corrupt_sensor.presentation_verified = true;
    require(!panel_dashboard_selection_feature(&corrupt_sensor, &cached),
            "unsupported cached sensor metadata must fail closed");

    easyiot_feature_t climate[] = {climate_feature("sensor-1", "SHT4X")};
    panel_dashboard_registry_t climate_registry{};
    require(panel_dashboard_replace_device(&current, "board-a", climate, 1,
                                           &climate_registry) ==
                PANEL_DASHBOARD_UPDATE_OK &&
                panel_dashboard_selection_feature(
                    &climate_registry.items[0], &cached) &&
                cached.kind == EASYIOT_FEATURE_SENSOR &&
                std::strcmp(cached.driver, "SHT4X") == 0,
            "verified climate presentation must remain read-only in cache");
    easyiot_feature_t unknown_sensor[] = {
        climate_feature("sensor-2", "UNKNOWN")};
    require(panel_dashboard_replace_device(&current, "board-a",
                                           unknown_sensor, 1, &updated) ==
                PANEL_DASHBOARD_UPDATE_INVALID,
            "unverified sensor drivers must fail closed at persistence");

    panel_device_registry_t devices{};
    devices.count = 1;
    std::strncpy(devices.devices[0].hardware_id, "board-a",
                 sizeof(devices.devices[0].hardware_id) - 1);
    devices.devices[0].dashboard_configured = true;
    panel_device_management_summary_t summary{};
    require(panel_device_management_summary(&devices, &two_devices, "board-a",
                                            &summary) &&
                summary.saved && summary.dashboard_configured &&
                summary.dashboard_control_count == 2,
            "device management must distinguish saved and dashboard state");
    require(!panel_device_management_summary(&devices, &two_devices, "board-c",
                                             &summary) &&
                !summary.saved && summary.dashboard_control_count == 0,
            "an unknown discovered device must not be presented as saved");
    std::strncpy(devices.devices[0].display_name, "Office board",
                 sizeof(devices.devices[0].display_name) - 1);
    std::strncpy(devices.devices[0].host, "192.0.2.10",
                 sizeof(devices.devices[0].host) - 1);
    std::strncpy(devices.devices[0].firmware, "v9.194",
                 sizeof(devices.devices[0].firmware) - 1);
    devices.devices[0].port = 80;
    std::strncpy(devices.devices[0].username, "must-not-leak",
                 sizeof(devices.devices[0].username) - 1);
    std::strncpy(devices.devices[0].password, "must-not-leak",
                 sizeof(devices.devices[0].password) - 1);
    panel_saved_device_view_t saved_views[1]{};
    require(panel_saved_device_views(&devices, &two_devices, saved_views, 1) ==
                1 &&
                std::strcmp(saved_views[0].hardware_id, "board-a") == 0 &&
                std::strcmp(saved_views[0].display_name, "Office board") == 0 &&
                std::strcmp(saved_views[0].host, "192.0.2.10") == 0 &&
                std::strcmp(saved_views[0].firmware, "v9.194") == 0 &&
                saved_views[0].port == 80 &&
                saved_views[0].dashboard_control_count == 2,
            "saved-device UI views must contain only redacted reconnect data");
    require(!contains_bytes(&saved_views[0], sizeof(saved_views[0]),
                            "must-not-leak"),
            "saved-device UI views must never copy credentials");
    devices.devices[0].port = 0;
    require(panel_saved_device_views(&devices, &two_devices, saved_views, 1) ==
                0,
            "saved-device UI views must reject unusable reconnect endpoints");
    devices.devices[0].port = 80;
    devices.count = PANEL_DEVICE_CREDENTIAL_MAX + 1;
    require(!panel_device_management_summary(&devices, &two_devices, "board-a",
                                             &summary),
            "corrupt registry counts must fail closed");

    panel_dashboard_profile_store_t profiles{};
    require(panel_dashboard_profile_store_valid(&profiles),
            "an empty profile store must be valid");
    panel_dashboard_profile_store_t profiled{};
    require(panel_dashboard_profile_set(&profiles, 101, &replaced,
                                        &profiled) ==
                PANEL_DASHBOARD_UPDATE_OK,
            "a network profile must accept a bounded dashboard");
    panel_dashboard_registry_t active{};
    require(panel_dashboard_profile_get(&profiled, 101, &active) &&
                active.count == replaced.count &&
                panel_dashboard_contains(&active, "board-a", "out-3"),
            "network profile lookup must return only its dashboard");
    require(panel_dashboard_profile_get(&profiled, 202, &active) &&
                active.count == 0,
            "an unknown network must start with an empty dashboard");

    panel_dashboard_profile_store_t legacy_profiles{};
    legacy_profiles.unassigned = two_devices;
    panel_dashboard_profile_store_t home_profiles{};
    bool claimed = false;
    require(panel_dashboard_profile_claim_device(
                &legacy_profiles, 202, "board-a", &home_profiles,
                &claimed) == PANEL_DASHBOARD_UPDATE_OK && claimed &&
                home_profiles.unassigned.count == 1,
            "legacy entries must move only after their board is authenticated");
    require(panel_dashboard_profile_get(&home_profiles, 202, &active) &&
                active.count == 2 &&
                panel_dashboard_contains(&active, "board-a", "out-1") &&
                !panel_dashboard_contains(&active, "board-b", "out-1"),
            "home profile must not consume an unobserved office board");
    panel_dashboard_profile_store_t office_profiles{};
    claimed = false;
    require(panel_dashboard_profile_claim_device(
                &home_profiles, 303, "board-b", &office_profiles,
                &claimed) == PANEL_DASHBOARD_UPDATE_OK && claimed &&
                office_profiles.unassigned.count == 0,
            "the remaining board must be independently claimable elsewhere");
    require(panel_dashboard_profile_get(&office_profiles, 303, &active) &&
                active.count == 1 &&
                panel_dashboard_contains(&active, "board-b", "out-1"),
            "office profile must retain its own selection");

    panel_dashboard_profile_store_t profile_capacity{};
    panel_dashboard_registry_t one = removed;
    for (uint64_t id = 1; id <= PANEL_DASHBOARD_PROFILE_MAX; ++id) {
        panel_dashboard_profile_store_t next{};
        require(panel_dashboard_profile_set(&profile_capacity, id, &one,
                                            &next) ==
                    PANEL_DASHBOARD_UPDATE_OK,
                "bounded profile slots must be usable");
        profile_capacity = next;
    }
    require(panel_dashboard_profile_set(
                &profile_capacity, PANEL_DASHBOARD_PROFILE_MAX + 1, &one,
                &profiled) == PANEL_DASHBOARD_UPDATE_CAPACITY,
            "a fifth location must fail explicitly rather than overwrite one");

    panel_device_registry_t removal_devices{};
    removal_devices.count = 2;
    std::strcpy(removal_devices.devices[0].hardware_id, "board-a");
    std::strcpy(removal_devices.devices[0].host, "192.0.2.10");
    removal_devices.devices[0].port = 80;
    std::strcpy(removal_devices.devices[0].username, "user-a");
    std::strcpy(removal_devices.devices[0].password, "secret-a");
    std::strcpy(removal_devices.devices[1].hardware_id, "board-b");
    std::strcpy(removal_devices.devices[1].host, "192.0.2.11");
    removal_devices.devices[1].port = 80;
    std::strcpy(removal_devices.devices[1].username, "user-b");
    std::strcpy(removal_devices.devices[1].password, "secret-b");
    panel_device_registry_t removal_devices_updated{};
    bool device_removed = false;
    require(panel_device_registry_remove(
                &removal_devices, "board-a", &removal_devices_updated,
                &device_removed) && device_removed &&
                removal_devices_updated.count == 1 &&
                std::strcmp(removal_devices_updated.devices[0].hardware_id,
                            "board-b") == 0 &&
                !contains_bytes(&removal_devices_updated,
                                sizeof(removal_devices_updated), "secret-a"),
            "complete removal must compact the device registry and scrub the removed credentials");
    device_removed = true;
    require(panel_device_registry_remove(
                &removal_devices, "board-missing", &removal_devices_updated,
                &device_removed) && !device_removed &&
                std::memcmp(&removal_devices, &removal_devices_updated,
                            sizeof(removal_devices)) == 0,
            "removing an unknown saved board must be an explicit no-op");

    panel_dashboard_profile_store_t removal_profiles{};
    removal_profiles.unassigned = two_devices;
    panel_dashboard_registry_t home_dashboard = two_devices;
    home_dashboard.items[0].slot = 2;
    home_dashboard.items[1].slot = 5;
    home_dashboard.items[2].slot = 9;
    require(panel_dashboard_profile_set(&removal_profiles, 1001,
                                        &home_dashboard,
                                        &profiled) ==
                PANEL_DASHBOARD_UPDATE_OK,
            "removal fixture must create the first profile");
    panel_dashboard_registry_t only_board_a{};
    panel_dashboard_registry_t empty_dashboard{};
    easyiot_feature_t only_feature[] = {feature("out-7")};
    require(panel_dashboard_replace_device(
                &empty_dashboard, "board-a", only_feature, 1,
                &only_board_a) == PANEL_DASHBOARD_UPDATE_OK,
            "removal fixture must create an all-target profile");
    panel_dashboard_profile_store_t two_removal_profiles{};
    require(panel_dashboard_profile_set(&profiled, 1002, &only_board_a,
                                        &two_removal_profiles) ==
                PANEL_DASHBOARD_UPDATE_OK,
            "removal fixture must create the second profile");
    panel_dashboard_profile_store_t removal_profiles_updated{};
    bool dashboard_removed = false;
    require(panel_dashboard_profile_remove_device(
                &two_removal_profiles, "board-a",
                &removal_profiles_updated, &dashboard_removed) &&
                dashboard_removed && removal_profiles_updated.count == 1 &&
                removal_profiles_updated.unassigned.count == 1 &&
                !panel_dashboard_contains(
                    &removal_profiles_updated.unassigned, "board-a",
                    "out-1") &&
                panel_dashboard_profile_get(&removal_profiles_updated, 1001,
                                            &active) &&
                active.count == 1 && active.items[0].slot == 9 &&
                std::strcmp(active.items[0].hardware_id, "board-b") == 0,
            "complete removal must purge every profile, drop empty profiles, and preserve remaining fixed slots");
    return 0;
}
