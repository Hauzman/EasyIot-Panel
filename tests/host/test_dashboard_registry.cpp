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

static easyiot_feature_t feature(const char *id)
{
    easyiot_feature_t value{};
    std::strncpy(value.id, id, sizeof(value.id) - 1);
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
                panel_dashboard_contains(&updated, "board-a", "out-1"),
            "selection must preserve composite keys");
    require(!panel_dashboard_contains(&updated, "board-b", "out-1"),
            "same stable ID on another board must remain distinct");

    easyiot_feature_t second[] = {feature("out-1")};
    panel_dashboard_registry_t two_devices{};
    require(panel_dashboard_replace_device(&updated, "board-b", second, 1,
                                           &two_devices) ==
                PANEL_DASHBOARD_UPDATE_OK &&
                two_devices.count == 3,
            "a second board may use the same stable ID");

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
    return 0;
}
