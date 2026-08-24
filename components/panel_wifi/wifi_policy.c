#include "wifi_policy.h"

// Values are defined by IEEE 802.11 and ESP-IDF's wifi_err_reason_t. Keeping
// them here makes the policy host-testable without ESP-IDF headers.
enum {
    REASON_AUTH_EXPIRE = 2,
    REASON_4WAY_HANDSHAKE_TIMEOUT = 15,
    REASON_AUTH_FAIL = 202,
    REASON_HANDSHAKE_TIMEOUT = 204,
};

uint32_t wifi_policy_backoff_ms(uint32_t attempt, uint32_t jitter_seed)
{
    const uint32_t capped_attempt = attempt > 5U ? 5U : attempt;
    uint32_t delay_ms = 1000U << capped_attempt;
    if (delay_ms > 30000U) {
        delay_ms = 30000U;
    }

    const uint32_t jitter_ms = jitter_seed % 501U;
    return delay_ms > 30000U - jitter_ms ? 30000U : delay_ms + jitter_ms;
}

bool wifi_policy_is_auth_failure(uint16_t disconnect_reason)
{
    return disconnect_reason == REASON_AUTH_EXPIRE ||
           disconnect_reason == REASON_4WAY_HANDSHAKE_TIMEOUT ||
           disconnect_reason == REASON_AUTH_FAIL ||
           disconnect_reason == REASON_HANDSHAKE_TIMEOUT;
}
