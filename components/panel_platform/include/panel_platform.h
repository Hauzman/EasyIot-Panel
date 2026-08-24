#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t panel_platform_init(void);
void panel_platform_lock(void);
void panel_platform_unlock(void);

#ifdef __cplusplus
}
#endif
