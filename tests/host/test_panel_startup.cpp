#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "panel_startup.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    const panel_startup_stage_t stages[] = {
        PANEL_STARTUP_DISPLAY_READY,
        PANEL_STARTUP_WIFI_READY,
        PANEL_STARTUP_DISCOVERY_READY,
        PANEL_STARTUP_SESSION_READY,
        PANEL_STARTUP_OPEN_HOME,
    };
    uint8_t previous = 0;
    for (panel_startup_stage_t stage : stages) {
        const panel_startup_info_t info = panel_startup_info(stage);
        require(info.percent > previous,
                "startup progress must increase at every completed stage");
        require(info.status && info.status[0],
                "every startup stage must have visible truthful status");
        previous = info.percent;
    }
    require(previous == 100, "complete startup stage must reach 100 percent");
    require(panel_startup_info((panel_startup_stage_t)99).percent == 0,
            "unknown startup stage must fail closed at zero");
    require(panel_startup_network_stage(false, PANEL_WIFI_UNCONFIGURED, 14999) ==
            PANEL_STARTUP_SESSION_READY, "an empty queue is not an unconfigured network");
    require(panel_startup_network_stage(false, PANEL_WIFI_UNCONFIGURED, 15000) ==
            PANEL_STARTUP_OPEN_SETUP, "no Wi-Fi events must still lead to setup");
    const panel_wifi_state_t waiting[] = {PANEL_WIFI_SCANNING, PANEL_WIFI_CONNECTING, PANEL_WIFI_RECONNECTING};
    for (auto state : waiting) {
        const auto info = panel_startup_info(panel_startup_network_stage(true, state, 14999));
        require(info.percent == 90 && info.status[0], "waiting for network must not complete the bar");
        require(panel_startup_network_stage(true, state, 15000) == PANEL_STARTUP_OPEN_SETUP,
                "every network wait has a bounded fallback");
    }
    const panel_wifi_state_t setup[] = {PANEL_WIFI_UNCONFIGURED, PANEL_WIFI_AUTH_FAILED, PANEL_WIFI_FAILED};
    for (auto state : setup) {
        require(panel_startup_network_stage(true, state, 899) == PANEL_STARTUP_SESSION_READY &&
                panel_startup_network_stage(true, state, 900) == PANEL_STARTUP_OPEN_SETUP,
                "setup opens after the minimum hold without waiting for the deadline");
    }
    require(panel_startup_network_stage(true, PANEL_WIFI_ONLINE, 899) == PANEL_STARTUP_NETWORK_JOINED &&
            panel_startup_network_stage(true, PANEL_WIFI_ONLINE, 900) == PANEL_STARTUP_OPEN_HOME &&
            panel_startup_network_stage(true, PANEL_WIFI_ONLINE, 15000) == PANEL_STARTUP_OPEN_HOME,
            "an acquired address opens Home, including at the deadline");
    require(panel_startup_info(PANEL_STARTUP_OPEN_SETUP).percent == 100 &&
            std::strcmp(panel_startup_info(PANEL_STARTUP_OPEN_HOME).status,
                        panel_startup_info(PANEL_STARTUP_OPEN_SETUP).status) != 0,
            "both terminal frames identify the actual destination");
    return 0;
}
