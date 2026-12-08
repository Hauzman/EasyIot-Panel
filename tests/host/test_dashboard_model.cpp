#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "dashboard_model.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static easyiot_feature_t feature(const char *id, bool supported, int32_t state)
{
    easyiot_feature_t item{};
    std::strncpy(item.id, id, sizeof(item.id) - 1);
    item.kind = EASYIOT_FEATURE_ACTUATOR;
    item.state_kind = EASYIOT_STATE_NUMBER;
    item.numeric_state = state;
    item.milestone_binary_control = supported;
    return item;
}

static easyiot_feature_t climate(const char *id, const char *driver)
{
    easyiot_feature_t item{};
    std::strncpy(item.id, id, sizeof(item.id) - 1);
    std::strncpy(item.family, "CLIMATE", sizeof(item.family) - 1);
    std::strncpy(item.driver, driver, sizeof(item.driver) - 1);
    item.kind = EASYIOT_FEATURE_SENSOR;
    return item;
}

int main()
{
    constexpr size_t kDashboardCapacity = 9;
    require(dashboard_identity_matches("board-a", "switch-1", "board-a",
                                       "switch-1"),
            "the composite identity must match both keys");
    require(!dashboard_identity_matches("board-a", "switch-1", "board-b",
                                        "switch-1"),
            "the same stable ID on another board must not match");
    require(!dashboard_identity_matches("board-a", "switch-1", "board-a",
                                        "switch-2"),
            "different stable IDs on one board must not match");
    require(!dashboard_identity_matches("", "switch-1", "board-a",
                                        "switch-1"),
            "empty identity fields must fail closed");
    require(dashboard_control_should_render(false, true),
            "panel Wi-Fi loss must retain tiles because LAN absence is unknown");
    require(!dashboard_control_should_render(true, true),
            "a confirmed-offline session may be omitted while Wi-Fi is online");
    require(dashboard_control_should_render(true, false),
            "non-offline session states must remain visible");
    require(dashboard_health_for_counts(4, 0, 0, 0) ==
                DASHBOARD_HEALTH_LIVE,
            "all healthy controls must aggregate to live");
    require(dashboard_health_for_counts(3, 1, 0, 0) ==
                DASHBOARD_HEALTH_PARTIAL,
            "one reconnecting device must prevent a global live claim");
    require(dashboard_health_for_counts(3, 0, 1, 0) ==
                DASHBOARD_HEALTH_ERROR,
            "an authentication or protocol failure must dominate");
    require(dashboard_health_for_counts(0, 0, 0, 2) ==
                DASHBOARD_HEALTH_OFFLINE &&
                std::strcmp(dashboard_health_text(DASHBOARD_HEALTH_OFFLINE),
                            "OFFLINE") == 0,
            "no healthy device must aggregate to offline");
    easyiot_feature_t input[] = {
        feature("unsupported", false, 0),
        feature("switch-a", true, 0),
        feature("invalid-state", true, 50),
        feature("switch-b", true, 100),
        climate("office-air", "DHT_22"),
        climate("unknown-sensor", "OTHER"),
    };
    easyiot_feature_t output[kDashboardCapacity]{};
    const size_t count = dashboard_collect_supported_features(
        input, sizeof(input) / sizeof(input[0]), output,
        kDashboardCapacity);
    require(count == 3,
            "truthful binary controls and verified climate sensors may reach dashboard");
    require(std::strcmp(output[0].id, "switch-a") == 0 &&
                std::strcmp(output[1].id, "switch-b") == 0 &&
                std::strcmp(output[2].id, "office-air") == 0,
            "supported feature order and stable IDs must be preserved");
    require(dashboard_feature_supported(&input[4]),
            "verified climate sensor must be selectable");
    require(!dashboard_feature_supported(&input[5]),
            "unknown climate driver must fail closed");

    easyiot_feature_t catalog[EASYIOT_FEATURE_MAX]{};
    for (size_t i = 0; i < EASYIOT_FEATURE_MAX; ++i) {
        char id[16];
        std::snprintf(id, sizeof(id), "item-%u", static_cast<unsigned>(i));
        catalog[i] = feature(id, i != 0 && i != 8, 0);
    }
    const size_t available = dashboard_collect_supported_features(
        catalog, EASYIOT_FEATURE_MAX, catalog, EASYIOT_FEATURE_MAX);
    require(available == EASYIOT_FEATURE_MAX - 2 &&
            std::strcmp(catalog[0].id, "item-1") == 0 &&
            std::strcmp(catalog[7].id, "item-9") == 0 &&
            std::strcmp(catalog[available - 1].id, "item-63") == 0,
            "in-place filtering keeps eligible controls beyond the first nine");

    easyiot_feature_t limited[1]{};
    require(dashboard_collect_supported_features(
                input, sizeof(input) / sizeof(input[0]), limited, 1) == 1,
            "collection must obey the supplied dashboard capacity");
    require(dashboard_collect_supported_features(
                input, 6, NULL, kDashboardCapacity) == 0,
            "null output must fail closed");
    return 0;
}
