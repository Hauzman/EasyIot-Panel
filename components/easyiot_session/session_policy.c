#include "easyiot_session.h"

#include <ctype.h>
#include <errno.h>
#include <string.h>

easyiot_session_state_t easyiot_session_state_for_http_status(int status)
{
    if (status >= 200 && status < 300) return EASYIOT_SESSION_CONFIG_READY;
    if (status == 401) return EASYIOT_SESSION_AUTH_FAILED;
    if (status == 409) return EASYIOT_SESSION_BUSY;
    return EASYIOT_SESSION_HTTP_ERROR;
}

easyiot_session_update_result_t easyiot_session_update_http_result(
    bool response_complete, int status)
{
    if (!response_complete) return EASYIOT_SESSION_UPDATE_UNCONFIRMED;
    if (status == 200) return EASYIOT_SESSION_UPDATE_ACCEPTED;
    if (status >= 400 && status < 500) return EASYIOT_SESSION_UPDATE_REJECTED;
    return EASYIOT_SESSION_UPDATE_UNCONFIRMED;
}

bool easyiot_session_host_valid(const char *host)
{
    if (!host) return false;
    size_t length = strnlen(host, EASYIOT_SESSION_HOST_MAX + 1);
    if (!length || length > EASYIOT_SESSION_HOST_MAX ||
        host[0] == '.' || host[0] == '-' ||
        host[length - 1] == '.' || host[length - 1] == '-') return false;
    for (size_t index = 0; index < length; ++index) {
        const unsigned char character = (unsigned char)host[index];
        if (!isalnum(character) && character != '.' && character != '-')
            return false;
        if (character == '.' && index > 0 && host[index - 1] == '.')
            return false;
    }
    return true;
}

bool easyiot_session_credentials_valid(const char *username,
                                       const char *password)
{
    const size_t username_length =
        username ? strnlen(username, EASYIOT_SESSION_USERNAME_MAX + 1) : 0;
    const size_t password_length =
        password ? strnlen(password, EASYIOT_SESSION_PASSWORD_MAX + 1) : 0;
    if (username_length > EASYIOT_SESSION_USERNAME_MAX ||
        password_length > EASYIOT_SESSION_PASSWORD_MAX)
        return false;
    return username_length > 0 || password_length == 0;
}

bool easyiot_session_endpoint_matches(const char *known_host,
                                      uint16_t known_port,
                                      const char *candidate_host,
                                      uint16_t candidate_port)
{
    return known_host && known_host[0] && candidate_host &&
           candidate_host[0] && known_port != 0 &&
           known_port == candidate_port &&
           strcmp(known_host, candidate_host) == 0;
}

bool easyiot_session_state_needs_discovery(easyiot_session_state_t state)
{
    return easyiot_session_state_is_unreachable(state) ||
           state == EASYIOT_SESSION_LIVE_RECONNECTING;
}

easyiot_session_state_t easyiot_session_state_for_transport(
    bool name_resolution_failed, bool timed_out, int socket_errno)
{
    if (name_resolution_failed)
        return EASYIOT_SESSION_NAME_RESOLUTION_FAILED;
    if (timed_out || socket_errno == ETIMEDOUT || socket_errno == EAGAIN)
        return EASYIOT_SESSION_TIMEOUT;
    if (socket_errno == ECONNREFUSED)
        return EASYIOT_SESSION_CONNECTION_REFUSED;
    return EASYIOT_SESSION_OFFLINE;
}

bool easyiot_session_state_is_unreachable(easyiot_session_state_t state)
{
    return state == EASYIOT_SESSION_OFFLINE ||
           state == EASYIOT_SESSION_TIMEOUT ||
           state == EASYIOT_SESSION_NAME_RESOLUTION_FAILED ||
           state == EASYIOT_SESSION_CONNECTION_REFUSED;
}

bool easyiot_session_control_input_valid(const char *stable_id,
                                         int32_t requested_state)
{
    if (!stable_id || (requested_state != 0 && requested_state != 100))
        return false;
    const size_t length = strnlen(stable_id, 24);
    return length > 0 && length < 24;
}

easyiot_session_state_t easyiot_session_command_state(
    bool has_fresh_actual_state, int32_t actual_state,
    int32_t requested_state)
{
    return has_fresh_actual_state && actual_state == requested_state
               ? EASYIOT_SESSION_COMMAND_CONFIRMED
               : EASYIOT_SESSION_COMMAND_UNCONFIRMED;
}

uint32_t easyiot_session_retry_delay_ms(uint8_t attempt, uint32_t random_value)
{
    const uint8_t exponent = attempt > 4 ? 4 : attempt;
    uint32_t base = 1000U << exponent;
    if (base > 15000U) base = 15000U;
    const uint32_t jitter_limit = base / 4U;
    return base + (jitter_limit ? random_value % (jitter_limit + 1U) : 0U);
}

uint8_t easyiot_session_retry_attempt_after_stream(bool was_online,
                                                   uint8_t attempt)
{
    if (was_online) return 0;
    return attempt < UINT8_MAX ? (uint8_t)(attempt + 1U) : UINT8_MAX;
}

uint32_t easyiot_session_refresh_begin(
    const easyiot_session_refresh_health_t *health)
{
    return health ? health->evidence_epoch : 0;
}

easyiot_session_refresh_failure_result_t easyiot_session_refresh_failed(
    easyiot_session_refresh_health_t *health, uint32_t started_epoch)
{
    if (!health || health->evidence_epoch != started_epoch)
        return EASYIOT_SESSION_REFRESH_FAILURE_STALE;
    if (health->failure_count < UINT8_MAX) ++health->failure_count;
    if (health->failure_count < EASYIOT_SESSION_REFRESH_FAILURE_THRESHOLD ||
        health->offline_published)
        return EASYIOT_SESSION_REFRESH_FAILURE_COUNTED;
    health->offline_published = true;
    return EASYIOT_SESSION_REFRESH_FAILURE_OFFLINE;
}

bool easyiot_session_reachability_confirmed(
    easyiot_session_refresh_health_t *health)
{
    if (!health) return false;
    const bool recovered = health->offline_published;
    health->failure_count = 0;
    health->offline_published = false;
    ++health->evidence_epoch;
    return recovered;
}

easyiot_session_background_refresh_action_t
easyiot_session_background_refresh_action(easyiot_session_state_t state)
{
    if (state == EASYIOT_SESSION_CONFIG_READY)
        return EASYIOT_SESSION_BACKGROUND_REFRESH_ACCEPT;
    /* HTTP 409 is the EasyIot feature-access lease refusing a non-blocking
     * snapshot. A periodic refresh must yield to that foreground/device work;
     * it is neither lost reachability nor a durable user-facing issue. */
    if (state == EASYIOT_SESSION_BUSY)
        return EASYIOT_SESSION_BACKGROUND_REFRESH_DEFER;
    if (easyiot_session_state_is_unreachable(state))
        return EASYIOT_SESSION_BACKGROUND_REFRESH_REACHABILITY_FAILURE;
    return EASYIOT_SESSION_BACKGROUND_REFRESH_REPORT_FAILURE;
}

bool easyiot_session_protocol_retry_allowed(easyiot_session_state_t state,
                                            uint8_t attempt)
{
    return state == EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR && attempt == 0;
}

bool easyiot_session_automatic_restore_retry_allowed(
    easyiot_session_state_t state, uint8_t attempt)
{
    if (state == EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR)
        return attempt < EASYIOT_SESSION_CONFIG_RESTORE_RETRY_MAX;
    return state == EASYIOT_SESSION_BUSY ||
           state == EASYIOT_SESSION_OFFLINE ||
           state == EASYIOT_SESSION_TIMEOUT ||
           state == EASYIOT_SESSION_NAME_RESOLUTION_FAILED ||
           state == EASYIOT_SESSION_CONNECTION_REFUSED ||
           state == EASYIOT_SESSION_HTTP_ERROR;
}

uint32_t easyiot_session_automatic_restore_retry_delay_ms(uint8_t attempt)
{
    static const uint32_t delays[] = {5000U, 10000U, 20000U, 30000U};
    const size_t index = attempt < (sizeof(delays) / sizeof(delays[0]))
                             ? attempt
                             : (sizeof(delays) / sizeof(delays[0])) - 1U;
    return delays[index];
}

bool easyiot_session_http_busy_retry_allowed(uint8_t attempt)
{
    return attempt < EASYIOT_SESSION_HTTP_BUSY_RETRY_MAX;
}

uint32_t easyiot_session_http_busy_retry_delay_ms(void)
{
    return 120U;
}

easyiot_session_issue_t easyiot_session_issue_for_state(
    easyiot_session_state_t state)
{
    switch (state) {
    case EASYIOT_SESSION_AUTH_FAILED:
        return EASYIOT_SESSION_ISSUE_AUTHENTICATION;
    case EASYIOT_SESSION_BUSY:
        return EASYIOT_SESSION_ISSUE_BUSY;
    case EASYIOT_SESSION_CAPACITY_REACHED:
        return EASYIOT_SESSION_ISSUE_CAPACITY;
    case EASYIOT_SESSION_OFFLINE:
        return EASYIOT_SESSION_ISSUE_OFFLINE;
    case EASYIOT_SESSION_TIMEOUT:
        return EASYIOT_SESSION_ISSUE_TIMEOUT;
    case EASYIOT_SESSION_NAME_RESOLUTION_FAILED:
        return EASYIOT_SESSION_ISSUE_NAME_RESOLUTION;
    case EASYIOT_SESSION_CONNECTION_REFUSED:
        return EASYIOT_SESSION_ISSUE_CONNECTION_REFUSED;
    case EASYIOT_SESSION_HTTP_ERROR:
        return EASYIOT_SESSION_ISSUE_HTTP;
    case EASYIOT_SESSION_RESPONSE_TOO_LARGE:
        return EASYIOT_SESSION_ISSUE_RESPONSE;
    case EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR:
    case EASYIOT_SESSION_PROTOCOL_ERROR:
        return EASYIOT_SESSION_ISSUE_PROTOCOL;
    case EASYIOT_SESSION_UNSUPPORTED_FEATURES:
        return EASYIOT_SESSION_ISSUE_UNSUPPORTED;
    case EASYIOT_SESSION_IDENTITY_MISMATCH:
        return EASYIOT_SESSION_ISSUE_IDENTITY;
    case EASYIOT_SESSION_COMMAND_UNCONFIRMED:
        return EASYIOT_SESSION_ISSUE_COMMAND_UNCONFIRMED;
    case EASYIOT_SESSION_LIVE_RECONNECTING:
        return EASYIOT_SESSION_ISSUE_LIVE_UPDATE;
    default:
        return EASYIOT_SESSION_ISSUE_NONE;
    }
}

easyiot_session_diagnostics_t easyiot_session_diagnostics_after_state(
    easyiot_session_diagnostics_t previous, easyiot_session_state_t state)
{
    const easyiot_session_issue_t issue =
        easyiot_session_issue_for_state(state);
    if (issue != EASYIOT_SESSION_ISSUE_NONE) previous.last_issue = issue;
    if (state == EASYIOT_SESSION_LIVE_RECONNECTING &&
        previous.reconnect_count < UINT32_MAX)
        ++previous.reconnect_count;
    return previous;
}

easyiot_session_diagnostics_t easyiot_session_diagnostics_after_busy_recovery(
    easyiot_session_diagnostics_t previous)
{
    if (previous.busy_recovery_count < UINT32_MAX)
        ++previous.busy_recovery_count;
    return previous;
}
