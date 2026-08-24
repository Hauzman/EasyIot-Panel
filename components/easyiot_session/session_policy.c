#include "easyiot_session.h"

#include <ctype.h>
#include <string.h>

easyiot_session_state_t easyiot_session_state_for_http_status(int status)
{
    if (status >= 200 && status < 300) return EASYIOT_SESSION_CONFIG_READY;
    if (status == 401) return EASYIOT_SESSION_AUTH_FAILED;
    if (status == 409) return EASYIOT_SESSION_BUSY;
    return EASYIOT_SESSION_HTTP_ERROR;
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
