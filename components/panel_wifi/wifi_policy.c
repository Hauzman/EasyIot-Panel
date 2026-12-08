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

bool wifi_policy_auth_failure_is_terminal(uint16_t disconnect_reason,
                                          bool newly_submitted,
                                          uint8_t consecutive_failures)
{
    if (!wifi_policy_is_auth_failure(disconnect_reason) ||
        consecutive_failures == 0)
        return false;
    // AUTH_EXPIRE is also emitted during temporary association refusal on some
    // access points. Never discard an otherwise valid saved network after one
    // such boot-time event. Hard handshake failures from a newly submitted
    // password remain immediate so the user can correct it without waiting.
    if (disconnect_reason == REASON_AUTH_EXPIRE)
        return consecutive_failures >= 3;
    if (newly_submitted) return true;
    return consecutive_failures >= 2;
}

bool wifi_policy_retry_should_scan_saved(bool has_active_credentials,
                                         uint8_t saved_network_count,
                                         uint32_t reconnect_attempt)
{
    if (saved_network_count == 0) return false;
    // With no active credential, esp_wifi_connect() can only retry an empty or
    // rejected station configuration. A fresh scan is the only useful action.
    if (!has_active_credentials) return true;
    // Give the active network two direct retries before looking for another
    // saved network. A single-network panel keeps using the driver's bounded
    // reconnect path and avoids unnecessary active scans during brief outages.
    return saved_network_count > 1 && reconnect_attempt >= 2;
}

uint32_t wifi_policy_next_scan_generation(uint32_t current_generation)
{
    return current_generation == UINT32_MAX ? UINT32_C(1)
                                            : current_generation + 1U;
}

bool wifi_policy_scan_result_is_current(uint32_t result_generation,
                                        uint32_t active_generation)
{
    return result_generation != 0 && result_generation == active_generation;
}

uint64_t wifi_policy_network_id(const char *ssid)
{
    if (!ssid || !ssid[0]) return 0;
    // Stable identity only; this is not a security primitive. The SSID itself
    // never leaves the Wi-Fi manager or appears in diagnostics.
    uint64_t hash = UINT64_C(14695981039346656037);
    for (const unsigned char *byte = (const unsigned char *)ssid;
         *byte; ++byte) {
        hash ^= *byte;
        hash *= UINT64_C(1099511628211);
    }
    return hash ? hash : UINT64_C(1);
}

bool wifi_policy_can_forget_network(uint64_t expected, uint64_t active, const char *credential_ssid)
{
    return expected != 0 && expected == active && expected == wifi_policy_network_id(credential_ssid);
}
