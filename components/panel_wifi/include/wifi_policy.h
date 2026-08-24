#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t wifi_policy_backoff_ms(uint32_t attempt, uint32_t jitter_seed);
bool wifi_policy_is_auth_failure(uint16_t disconnect_reason);

#ifdef __cplusplus
}
#endif
