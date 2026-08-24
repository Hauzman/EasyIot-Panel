#include "panel_startup.h"

panel_startup_info_t panel_startup_info(panel_startup_stage_t stage)
{
    switch (stage) {
    case PANEL_STARTUP_DISPLAY_READY:
        return (panel_startup_info_t){20, "Display ready"};
    case PANEL_STARTUP_WIFI_READY:
        return (panel_startup_info_t){50, "Network services ready"};
    case PANEL_STARTUP_DISCOVERY_READY:
        return (panel_startup_info_t){70, "Local discovery ready"};
    case PANEL_STARTUP_SESSION_READY:
        return (panel_startup_info_t){90, "Device control ready"};
    case PANEL_STARTUP_COMPLETE:
        return (panel_startup_info_t){100, "Ready"};
    }
    return (panel_startup_info_t){0, "Starting"};
}
