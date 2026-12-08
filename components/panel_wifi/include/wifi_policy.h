#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t wifi_policy_backoff_ms(uint32_t attempt, uint32_t jitter_seed);
bool wifi_policy_is_auth_failure(uint16_t disconnect_reason);
bool wifi_policy_auth_failure_is_terminal(uint16_t disconnect_reason,
                                          bool newly_submitted,
                                          uint8_t consecutive_failures);
bool wifi_policy_retry_should_scan_saved(bool has_active_credentials,
                                         uint8_t saved_network_count,
                                         uint32_t reconnect_attempt);
uint32_t wifi_policy_next_scan_generation(uint32_t current_generation);
bool wifi_policy_scan_result_is_current(uint32_t result_generation,
                                        uint32_t active_generation);
uint64_t wifi_policy_network_id(const char *ssid);
bool wifi_policy_can_forget_network(uint64_t expected, uint64_t active, const char *credential_ssid);

#ifdef __cplusplus
}
#endif
