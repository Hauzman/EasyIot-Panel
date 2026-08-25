#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "panel_ui_policy.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    uint16_t port = 0;
    require(panel_ui_parse_port("80", &port) && port == 80,
            "HTTP port 80 must parse");
    require(panel_ui_parse_port("65535", &port) && port == 65535,
            "maximum TCP port must parse");
    require(!panel_ui_parse_port(nullptr, &port), "null port must fail");
    require(!panel_ui_parse_port("", &port), "empty port must fail");
    require(!panel_ui_parse_port("0", &port), "zero port must fail");
    require(!panel_ui_parse_port("65536", &port),
            "out-of-range port must fail");
    require(!panel_ui_parse_port("80x", &port),
            "non-numeric port must fail");

    const panel_session_status_t live =
        panel_ui_session_status(EASYIOT_SESSION_LIVE_ONLINE);
    require(std::strcmp(live.text, "LIVE") == 0 &&
                live.role == PANEL_STATUS_HEALTHY,
            "live SSE must render as healthy LIVE");
    const panel_session_status_t refreshed =
        panel_ui_session_status(EASYIOT_SESSION_CONFIG_REFRESHED);
    require(std::strcmp(refreshed.text, "LIVE") == 0 &&
                refreshed.role == PANEL_STATUS_HEALTHY,
            "metadata refresh must preserve healthy LIVE status");
    const panel_session_status_t reconnecting =
        panel_ui_session_status(EASYIOT_SESSION_LIVE_RECONNECTING);
    require(std::strcmp(reconnecting.text, "RECONNECTING") == 0 &&
                reconnecting.role == PANEL_STATUS_WARNING,
            "reconnecting SSE must remain an explicit warning");
    const panel_session_status_t pending =
        panel_ui_session_status(EASYIOT_SESSION_COMMAND_PENDING);
    require(std::strcmp(pending.text, "LIVE") == 0 &&
                pending.role == PANEL_STATUS_HEALTHY,
            "normal command confirmation must not replace the live status");
    const panel_session_status_t unconfirmed =
        panel_ui_session_status(EASYIOT_SESSION_COMMAND_UNCONFIRMED);
    require(std::strcmp(unconfirmed.text, "UNCONFIRMED") == 0 &&
                unconfirmed.role == PANEL_STATUS_ERROR,
            "unconfirmed command must never look successful");
    const panel_session_status_t auth =
        panel_ui_session_status(EASYIOT_SESSION_AUTH_FAILED);
    require(std::strcmp(auth.text, "AUTH FAILED") == 0 &&
                auth.role == PANEL_STATUS_ERROR,
            "authentication failure must remain explicit");
    const panel_session_status_t offline =
        panel_ui_session_status(EASYIOT_SESSION_OFFLINE);
    require(std::strcmp(offline.text, "OFFLINE") == 0 &&
                offline.role == PANEL_STATUS_NEUTRAL,
            "offline must not be displayed as healthy");
    return 0;
}
