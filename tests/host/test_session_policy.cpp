#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <initializer_list>

#include "easyiot_session.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    require(easyiot_session_state_for_http_status(200) ==
                EASYIOT_SESSION_CONFIG_READY,
            "200 should allow config parsing");
    require(easyiot_session_state_for_http_status(204) ==
                EASYIOT_SESSION_CONFIG_READY,
            "all 2xx statuses reach protocol validation");
    require(easyiot_session_state_for_http_status(401) ==
                EASYIOT_SESSION_AUTH_FAILED,
            "401 must be an authentication failure");
    require(easyiot_session_state_for_http_status(409) == EASYIOT_SESSION_BUSY,
            "409 must remain retryable busy");
    require(easyiot_session_state_for_http_status(500) ==
                EASYIOT_SESSION_HTTP_ERROR,
            "server errors must remain visible");
    require(easyiot_session_update_http_result(true, 200) ==
                EASYIOT_SESSION_UPDATE_ACCEPTED,
            "completed board update acknowledgement should be accepted");
    for (const int status : {401, 403, 404, 409})
        require(easyiot_session_update_http_result(true, status) ==
                    EASYIOT_SESSION_UPDATE_REJECTED,
                "board update rejection must be explicit");
    for (const int status : {0, 204, 301, 500, 503})
        require(easyiot_session_update_http_result(true, status) ==
                    EASYIOT_SESSION_UPDATE_UNCONFIRMED,
                "unknown update response must stay unconfirmed");
    require(easyiot_session_update_http_result(false, 200) ==
                EASYIOT_SESSION_UPDATE_UNCONFIRMED,
            "interrupted response cannot establish update acceptance");

    require(easyiot_session_host_valid("fan.local"),
            "mDNS hostname should be valid");
    require(easyiot_session_host_valid("192.168.2.10"),
            "IPv4 address should be valid");
    require(!easyiot_session_host_valid(""), "empty host must fail");
    require(!easyiot_session_host_valid("http://fan.local"),
            "schemes must not be accepted as hosts");
    require(!easyiot_session_host_valid("fan.local/config"),
            "paths must not be accepted as hosts");
    require(!easyiot_session_host_valid("fan..local"),
            "empty hostname labels must fail");
    require(!easyiot_session_host_valid("-fan.local"),
            "leading punctuation must fail");
    require(easyiot_session_credentials_valid("", ""),
            "debug firmware may allow an unauthenticated session");
    require(easyiot_session_credentials_valid("local-user", "local-password"),
            "local board credentials should be accepted");
    require(easyiot_session_credentials_valid("local-user", ""),
            "an empty password may be a valid board credential");
    require(!easyiot_session_credentials_valid("", "orphan-password"),
            "a password without a username must be rejected");
    require(easyiot_session_endpoint_matches(
                "192.168.2.10", 80, "192.168.2.10", 80),
            "identical discovered endpoint should reuse its session");
    require(!easyiot_session_endpoint_matches(
                "192.168.2.10", 80, "192.168.2.11", 80),
            "a DHCP address change must invalidate the cached endpoint");
    require(!easyiot_session_endpoint_matches(
                "192.168.2.10", 80, "192.168.2.10", 8080),
            "a port change must invalidate the cached endpoint");
    require(!easyiot_session_endpoint_matches(nullptr, 80,
                                               "192.168.2.10", 80),
            "a missing known endpoint cannot match");
    require(easyiot_session_state_needs_discovery(
                EASYIOT_SESSION_OFFLINE),
            "an unreachable saved endpoint should request rediscovery");
    require(easyiot_session_state_needs_discovery(
                EASYIOT_SESSION_LIVE_RECONNECTING),
            "an interrupted live endpoint should request rediscovery");
    require(!easyiot_session_state_needs_discovery(
                EASYIOT_SESSION_AUTH_FAILED),
            "bad credentials must not cause discovery churn");
    require(!easyiot_session_state_needs_discovery(
                EASYIOT_SESSION_LIVE_ONLINE),
            "a healthy live session must not cause discovery churn");
    require(easyiot_session_state_for_transport(true, false, 0) ==
                EASYIOT_SESSION_NAME_RESOLUTION_FAILED,
            "a proven resolver failure must remain distinct");
    require(easyiot_session_state_for_transport(false, true, 0) ==
                EASYIOT_SESSION_TIMEOUT,
            "a proven transport timeout must remain distinct");
    require(easyiot_session_state_for_transport(false, false, ETIMEDOUT) ==
                EASYIOT_SESSION_TIMEOUT,
            "socket timeout must remain distinct");
    require(easyiot_session_state_for_transport(false, false, EAGAIN) ==
                EASYIOT_SESSION_TIMEOUT,
            "socket retry timeout must remain distinct");
    require(easyiot_session_state_for_transport(false, false, ECONNREFUSED) ==
                EASYIOT_SESSION_CONNECTION_REFUSED,
            "connection refusal must remain distinct");
    require(easyiot_session_state_for_transport(false, false, 0) ==
                EASYIOT_SESSION_OFFLINE,
            "an unclassified network failure must fail closed as offline");
    require(easyiot_session_state_for_transport(true, true, ECONNREFUSED) ==
                EASYIOT_SESSION_NAME_RESOLUTION_FAILED,
            "specific resolver evidence must take precedence");
    require(easyiot_session_state_is_unreachable(EASYIOT_SESSION_OFFLINE) &&
                easyiot_session_state_is_unreachable(EASYIOT_SESSION_TIMEOUT) &&
                easyiot_session_state_is_unreachable(
                    EASYIOT_SESSION_NAME_RESOLUTION_FAILED) &&
                easyiot_session_state_is_unreachable(
                    EASYIOT_SESSION_CONNECTION_REFUSED),
            "all transport failures must participate in offline recovery");
    require(easyiot_session_state_needs_discovery(EASYIOT_SESSION_TIMEOUT) &&
                easyiot_session_state_needs_discovery(
                    EASYIOT_SESSION_NAME_RESOLUTION_FAILED) &&
                easyiot_session_state_needs_discovery(
                    EASYIOT_SESSION_CONNECTION_REFUSED),
            "all transport failures should request endpoint rediscovery");
    require(!easyiot_session_state_is_unreachable(
                EASYIOT_SESSION_AUTH_FAILED),
            "authentication failure is not network reachability evidence");
    require(easyiot_session_control_input_valid("stable-switch-id", 0),
            "binary off command should be valid");
    require(easyiot_session_control_input_valid("stable-switch-id", 100),
            "binary on command should be valid");
    require(!easyiot_session_control_input_valid("stable-switch-id", 1),
            "non-binary state must fail");
    require(!easyiot_session_control_input_valid("", 100),
            "empty stable id must fail");
    require(!easyiot_session_control_input_valid(
                "123456789012345678901234", 100),
            "overlong stable id must fail");
    require(easyiot_session_command_state(true, 100, 100) ==
                EASYIOT_SESSION_COMMAND_CONFIRMED,
            "matching fresh state must confirm a command");
    require(easyiot_session_command_state(true, 0, 100) ==
                EASYIOT_SESSION_COMMAND_UNCONFIRMED,
            "contradictory fresh state must not confirm a command");
    require(easyiot_session_command_state(false, 100, 100) ==
                EASYIOT_SESSION_COMMAND_UNCONFIRMED,
            "requested state without fresh evidence must not confirm");
    require(easyiot_session_retry_delay_ms(0, 0) == 1000,
            "first SSE retry starts at one second");
    require(easyiot_session_retry_delay_ms(1, 0) == 2000,
            "SSE retry must grow exponentially");
    require(easyiot_session_retry_delay_ms(7, 0) == 15000,
            "SSE retry base must be capped");
    require(easyiot_session_retry_delay_ms(7, UINT32_MAX) >= 15000 &&
                easyiot_session_retry_delay_ms(7, UINT32_MAX) <= 18750,
            "SSE retry jitter must remain bounded to 25 percent");
    require(easyiot_session_retry_attempt_after_stream(true, 7) == 0,
            "a proven live stream must reset accumulated retry backoff");
    require(easyiot_session_retry_attempt_after_stream(false, 0) == 1,
            "a failed stream attempt must increment retry backoff");
    require(easyiot_session_retry_attempt_after_stream(false, UINT8_MAX) ==
                UINT8_MAX,
            "stream retry attempt must saturate instead of wrapping");
    easyiot_session_refresh_health_t health{};
    const uint32_t first_refresh = easyiot_session_refresh_begin(&health);
    require(easyiot_session_refresh_failed(&health, first_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_COUNTED &&
                health.failure_count == 1 && !health.offline_published,
            "one metadata timeout must not hide a board");
    require(easyiot_session_refresh_failed(&health, first_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_OFFLINE &&
                health.failure_count == 2 && health.offline_published,
            "two consecutive metadata timeouts must confirm offline state");
    require(easyiot_session_refresh_failed(&health, first_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_COUNTED,
            "an already published offline state must not publish twice");
    require(easyiot_session_reachability_confirmed(&health) &&
                health.failure_count == 0 && !health.offline_published,
            "fresh reachability must clear offline evidence");
    require(easyiot_session_background_refresh_action(
                EASYIOT_SESSION_CONFIG_READY) ==
                EASYIOT_SESSION_BACKGROUND_REFRESH_ACCEPT,
            "a valid background snapshot must be accepted");
    require(easyiot_session_background_refresh_action(
                EASYIOT_SESSION_BUSY) ==
                EASYIOT_SESSION_BACKGROUND_REFRESH_DEFER,
            "device 409 must silently defer periodic metadata work");
    require(easyiot_session_background_refresh_action(
                EASYIOT_SESSION_TIMEOUT) ==
                EASYIOT_SESSION_BACKGROUND_REFRESH_REACHABILITY_FAILURE &&
                easyiot_session_background_refresh_action(
                    EASYIOT_SESSION_CONNECTION_REFUSED) ==
                    EASYIOT_SESSION_BACKGROUND_REFRESH_REACHABILITY_FAILURE,
            "transport failures must still feed bounded offline evidence");
    require(easyiot_session_background_refresh_action(
                EASYIOT_SESSION_AUTH_FAILED) ==
                EASYIOT_SESSION_BACKGROUND_REFRESH_REPORT_FAILURE &&
                easyiot_session_background_refresh_action(
                    EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR) ==
                EASYIOT_SESSION_BACKGROUND_REFRESH_REPORT_FAILURE,
            "authentication and protocol failures must remain diagnostic");
    require(easyiot_session_refresh_failed(&health, first_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_STALE &&
                health.failure_count == 0,
            "live evidence must invalidate an older in-flight failure");
    const uint32_t recovered_refresh = easyiot_session_refresh_begin(&health);
    require(easyiot_session_refresh_failed(&health, recovered_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_COUNTED &&
                health.failure_count == 1,
            "a refresh started after live evidence must count normally");
    health.failure_count = UINT8_MAX;
    require(easyiot_session_refresh_failed(&health, recovered_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_OFFLINE &&
                health.failure_count == UINT8_MAX,
            "metadata failure count must saturate instead of wrapping");
    easyiot_session_refresh_health_t stream_health{};
    const uint32_t stream_refresh =
        easyiot_session_refresh_begin(&stream_health);
    require(easyiot_session_refresh_failed(&stream_health, stream_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_COUNTED,
            "the first concurrent metadata failure must be tolerated");
    require(!easyiot_session_reachability_confirmed(&stream_health) &&
                stream_health.failure_count == 0,
            "an SSE chunk must clear a single pending metadata failure");
    require(easyiot_session_refresh_failed(&stream_health, stream_refresh) ==
                EASYIOT_SESSION_REFRESH_FAILURE_STALE &&
                !stream_health.offline_published,
            "a second old failure must not hide a stream that stayed live");
    require(easyiot_session_protocol_retry_allowed(
                EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR, 0),
            "the first invalid config response must receive one bounded retry");
    require(easyiot_session_http_busy_retry_allowed(0) &&
                easyiot_session_http_busy_retry_allowed(
                    EASYIOT_SESSION_HTTP_BUSY_RETRY_MAX - 1) &&
                !easyiot_session_http_busy_retry_allowed(
                    EASYIOT_SESSION_HTTP_BUSY_RETRY_MAX),
            "device HTTP busy retry must have a hard attempt bound");
    require(easyiot_session_http_busy_retry_delay_ms() == 120,
            "device HTTP busy retry must match the EasyIot WebUI cadence");
    require(!easyiot_session_protocol_retry_allowed(
                EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR, 1) &&
                !easyiot_session_protocol_retry_allowed(
                    EASYIOT_SESSION_PROTOCOL_ERROR, 0) &&
                !easyiot_session_protocol_retry_allowed(
                    EASYIOT_SESSION_AUTH_FAILED, 0) &&
                !easyiot_session_protocol_retry_allowed(
                    EASYIOT_SESSION_TIMEOUT, 0),
            "protocol retry must not loop or retry auth and transport failures");
    require(easyiot_session_automatic_restore_retry_allowed(
                EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR, 0) &&
                easyiot_session_automatic_restore_retry_allowed(
                    EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR,
                    EASYIOT_SESSION_CONFIG_RESTORE_RETRY_MAX - 1) &&
                !easyiot_session_automatic_restore_retry_allowed(
                    EASYIOT_SESSION_CONFIG_PROTOCOL_ERROR,
                    EASYIOT_SESSION_CONFIG_RESTORE_RETRY_MAX) &&
                easyiot_session_automatic_restore_retry_allowed(
                    EASYIOT_SESSION_TIMEOUT, UINT8_MAX) &&
                easyiot_session_automatic_restore_retry_allowed(
                    EASYIOT_SESSION_CONNECTION_REFUSED, UINT8_MAX) &&
                !easyiot_session_automatic_restore_retry_allowed(
                    EASYIOT_SESSION_AUTH_FAILED, 0) &&
                !easyiot_session_automatic_restore_retry_allowed(
                    EASYIOT_SESSION_IDENTITY_MISMATCH, 0) &&
                !easyiot_session_automatic_restore_retry_allowed(
                    EASYIOT_SESSION_UNSUPPORTED_FEATURES, 0),
            "automatic restore must bound malformed snapshots without "
            "stopping transient transport recovery");
    require(easyiot_session_automatic_restore_retry_delay_ms(0) == 5000U &&
                easyiot_session_automatic_restore_retry_delay_ms(1) ==
                    10000U &&
                easyiot_session_automatic_restore_retry_delay_ms(2) ==
                    20000U &&
                easyiot_session_automatic_restore_retry_delay_ms(3) ==
                    30000U &&
                easyiot_session_automatic_restore_retry_delay_ms(UINT8_MAX) ==
                    30000U,
            "automatic restore retry must back off and cap at 30 seconds");

    require(easyiot_session_issue_for_state(EASYIOT_SESSION_TIMEOUT) ==
                EASYIOT_SESSION_ISSUE_TIMEOUT &&
                easyiot_session_issue_for_state(
                    EASYIOT_SESSION_NAME_RESOLUTION_FAILED) ==
                    EASYIOT_SESSION_ISSUE_NAME_RESOLUTION &&
                easyiot_session_issue_for_state(
                    EASYIOT_SESSION_CONNECTION_REFUSED) ==
                    EASYIOT_SESSION_ISSUE_CONNECTION_REFUSED,
            "transport diagnostics must preserve the proven failure category");
    require(easyiot_session_issue_for_state(EASYIOT_SESSION_BUSY) ==
                EASYIOT_SESSION_ISSUE_BUSY &&
                easyiot_session_issue_for_state(
                    EASYIOT_SESSION_CAPACITY_REACHED) ==
                    EASYIOT_SESSION_ISSUE_CAPACITY,
            "device busy and panel capacity must remain distinct");
    require(easyiot_session_issue_for_state(
                EASYIOT_SESSION_CONFIG_READY) == EASYIOT_SESSION_ISSUE_NONE,
            "normal session progress must not erase the last issue");
    easyiot_session_diagnostics_t diagnostics{};
    diagnostics = easyiot_session_diagnostics_after_state(
        diagnostics, EASYIOT_SESSION_LIVE_RECONNECTING);
    require(diagnostics.reconnect_count == 1 &&
                diagnostics.last_issue == EASYIOT_SESSION_ISSUE_LIVE_UPDATE,
            "a visible live interruption must increment its diagnostic count");
    diagnostics = easyiot_session_diagnostics_after_state(
        diagnostics, EASYIOT_SESSION_LIVE_ONLINE);
    require(diagnostics.reconnect_count == 1 &&
                diagnostics.last_issue == EASYIOT_SESSION_ISSUE_LIVE_UPDATE,
            "recovery must retain historical last-issue evidence");
    diagnostics = easyiot_session_diagnostics_after_busy_recovery(diagnostics);
    require(diagnostics.busy_recovery_count == 1 &&
                diagnostics.last_issue == EASYIOT_SESSION_ISSUE_LIVE_UPDATE,
            "a healed HTTP busy response must be counted without erasing the last issue");
    diagnostics.reconnect_count = UINT32_MAX;
    diagnostics = easyiot_session_diagnostics_after_state(
        diagnostics, EASYIOT_SESSION_LIVE_RECONNECTING);
    require(diagnostics.reconnect_count == UINT32_MAX,
            "the live reconnect counter must saturate instead of wrapping");
    diagnostics.busy_recovery_count = UINT32_MAX;
    diagnostics = easyiot_session_diagnostics_after_busy_recovery(diagnostics);
    require(diagnostics.busy_recovery_count == UINT32_MAX,
            "the busy recovery counter must saturate instead of wrapping");
    return 0;
}
