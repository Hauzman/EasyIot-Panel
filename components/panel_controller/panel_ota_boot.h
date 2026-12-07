#pragma once

#include "esp_err.h"
#include "esp_timer.h"

#ifdef __cplusplus
extern "C" {
#endif

// Returns a timer for a pending first boot, or NULL for a normal boot.
esp_err_t panel_ota_boot_begin(esp_timer_handle_t *deadline);
esp_err_t panel_ota_boot_confirm(esp_timer_handle_t deadline);

#ifdef __cplusplus
}
#endif
