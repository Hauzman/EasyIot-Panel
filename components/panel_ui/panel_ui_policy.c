#include "panel_ui_policy.h"

bool panel_ui_parse_port(const char *text, uint16_t *port)
{
    if (!text || !text[0] || !port) return false;
    uint32_t value = 0;
    for (const char *cursor = text; *cursor; ++cursor) {
        if (*cursor < '0' || *cursor > '9') return false;
        value = (value * 10U) + (uint32_t)(*cursor - '0');
        if (value > UINT16_MAX) return false;
    }
    if (value == 0) return false;
    *port = (uint16_t)value;
    return true;
}

panel_session_status_t panel_ui_session_status(easyiot_session_state_t state)
{
    switch (state) {
    case EASYIOT_SESSION_CONFIG_READY:
    case EASYIOT_SESSION_CONFIG_REFRESHED:
    case EASYIOT_SESSION_COMMAND_CONFIRMED:
    case EASYIOT_SESSION_LIVE_ONLINE:
    case EASYIOT_SESSION_LIVE_UPDATE:
        return (panel_session_status_t){"LIVE", PANEL_STATUS_HEALTHY};
    case EASYIOT_SESSION_AUTHENTICATING:
    case EASYIOT_SESSION_LIVE_CONNECTING:
        return (panel_session_status_t){"CONNECTING", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_COMMAND_PENDING:
        return (panel_session_status_t){"LIVE", PANEL_STATUS_HEALTHY};
    case EASYIOT_SESSION_LIVE_RECONNECTING:
        return (panel_session_status_t){"RECONNECTING", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_BUSY:
        return (panel_session_status_t){"BUSY", PANEL_STATUS_WARNING};
    case EASYIOT_SESSION_OFFLINE:
        return (panel_session_status_t){"OFFLINE", PANEL_STATUS_NEUTRAL};
    case EASYIOT_SESSION_AUTH_FAILED:
        return (panel_session_status_t){"AUTH FAILED", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_COMMAND_UNCONFIRMED:
        return (panel_session_status_t){"UNCONFIRMED", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_HTTP_ERROR:
        return (panel_session_status_t){"HTTP ERROR", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_RESPONSE_TOO_LARGE:
        return (panel_session_status_t){"RESPONSE ERROR", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_IDENTITY_MISMATCH:
        return (panel_session_status_t){"WRONG DEVICE", PANEL_STATUS_ERROR};
    case EASYIOT_SESSION_PROTOCOL_ERROR:
    default:
        return (panel_session_status_t){"STREAM ERROR", PANEL_STATUS_ERROR};
    }
}
