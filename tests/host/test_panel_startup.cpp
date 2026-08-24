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
        PANEL_STARTUP_COMPLETE,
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
    return 0;
}
