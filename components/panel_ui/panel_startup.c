#include "panel_startup.h"

panel_startup_stage_t panel_startup_network_stage(bool received_state,
    panel_wifi_state_t state, uint32_t elapsed_ms)
{
    if (received_state && state == PANEL_WIFI_ONLINE)
        return elapsed_ms >= PANEL_STARTUP_MINIMUM_MS
                   ? PANEL_STARTUP_OPEN_HOME : PANEL_STARTUP_NETWORK_JOINED;
    if (elapsed_ms >= PANEL_STARTUP_WIFI_TIMEOUT_MS) return PANEL_STARTUP_OPEN_SETUP;
    if (!received_state) return PANEL_STARTUP_SESSION_READY;
    switch (state) {
    case PANEL_WIFI_SCANNING: return PANEL_STARTUP_FINDING_NETWORK;
    case PANEL_WIFI_CONNECTING: return PANEL_STARTUP_JOINING_NETWORK;
    case PANEL_WIFI_UNCONFIGURED:
    case PANEL_WIFI_AUTH_FAILED:
    case PANEL_WIFI_FAILED:
        if (elapsed_ms >= PANEL_STARTUP_MINIMUM_MS) return PANEL_STARTUP_OPEN_SETUP;
        break;
    default: break;
    }
    return PANEL_STARTUP_SESSION_READY;
}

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
        return (panel_startup_info_t){90, "Waiting for Wi-Fi"};
    case PANEL_STARTUP_FINDING_NETWORK:
        return (panel_startup_info_t){90, "Searching for Wi-Fi"};
    case PANEL_STARTUP_JOINING_NETWORK:
        return (panel_startup_info_t){90, "Connecting to Wi-Fi"};
    case PANEL_STARTUP_NETWORK_JOINED:
        return (panel_startup_info_t){90, "Wi-Fi connected"};
    case PANEL_STARTUP_OPEN_HOME:
        return (panel_startup_info_t){100, "Opening Home"};
    case PANEL_STARTUP_OPEN_SETUP:
        return (panel_startup_info_t){100, "Opening Wi-Fi setup"};
    }
    return (panel_startup_info_t){0, "Starting"};
}
