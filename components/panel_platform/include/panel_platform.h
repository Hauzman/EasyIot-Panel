#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "panel_display_power.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t panel_platform_init(void);
esp_err_t panel_platform_set_display_timeout(panel_display_timeout_t timeout);
bool panel_platform_display_is_on(void);
void panel_platform_lock(void);
void panel_platform_unlock(void);

#ifdef __cplusplus
}
#endif
