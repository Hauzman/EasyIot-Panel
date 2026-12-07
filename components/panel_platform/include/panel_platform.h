#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "panel_display_power.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t panel_platform_init(void);
esp_err_t panel_platform_set_display_timeout(panel_display_timeout_t timeout);
esp_err_t panel_platform_set_update_display_mode(bool installing);
bool panel_platform_display_is_on(void);
esp_err_t panel_platform_verify_display_refresh(uint32_t timeout_ms);
// Returns lifetime minimum free stack bytes, or UINT32_MAX before task creation.
uint32_t panel_platform_task_stack_headroom_bytes(void);
void panel_platform_lock(void);
void panel_platform_unlock(void);

#ifdef __cplusplus
}
#endif
