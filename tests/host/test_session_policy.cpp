#include <cstdio>
#include <cstdlib>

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
    return 0;
}
