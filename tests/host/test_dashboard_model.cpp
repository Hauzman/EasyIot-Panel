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

int main()
{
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
    };
    easyiot_feature_t output[6]{};
    const size_t count = dashboard_collect_supported_controls(
        input, sizeof(input) / sizeof(input[0]), output, 6);
    require(count == 2, "only truthful binary controls may reach dashboard");
    require(std::strcmp(output[0].id, "switch-a") == 0 &&
                std::strcmp(output[1].id, "switch-b") == 0,
            "control order and stable IDs must be preserved");

    easyiot_feature_t limited[1]{};
    require(dashboard_collect_supported_controls(
                input, sizeof(input) / sizeof(input[0]), limited, 1) == 1,
            "collection must obey the supplied dashboard capacity");
    require(dashboard_collect_supported_controls(input, 4, NULL, 6) == 0,
            "null output must fail closed");
    return 0;
}
