#include "panel_ota_boot.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"

enum { STARTUP_TIMEOUT_US = 10000000 };
static const char *TAG = "panel_ota_boot";

static void validation_timeout(void *context)
{
    (void)context;
    ESP_LOGE(TAG, "OTA startup validation timed out");
    // The bootloader rejects a pending image on the next boot.
    esp_restart();
}

esp_err_t panel_ota_boot_begin(esp_timer_handle_t *deadline)
{
    if (!deadline) return ESP_ERR_INVALID_ARG;
    *deadline = NULL;
    esp_ota_img_states_t state;
    const esp_err_t read = esp_ota_get_state_partition(
        esp_ota_get_running_partition(), &state);
    if (read == ESP_ERR_NOT_SUPPORTED || read == ESP_ERR_NOT_FOUND)
        return ESP_OK;
    ESP_RETURN_ON_ERROR(read, TAG, "Reading OTA boot state failed");
    if (state != ESP_OTA_IMG_PENDING_VERIFY) return ESP_OK;

    const esp_timer_create_args_t timer = {
        .callback = validation_timeout,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "ota_boot",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer, deadline), TAG,
                        "Creating OTA startup deadline failed");
    const esp_err_t started = esp_timer_start_once(*deadline, STARTUP_TIMEOUT_US);
    if (started != ESP_OK) {
        esp_timer_delete(*deadline);
        *deadline = NULL;
        return started;
    }
    ESP_LOGI(TAG, "Validating local startup for OTA");
    return ESP_OK;
}

esp_err_t panel_ota_boot_confirm(esp_timer_handle_t deadline)
{
    if (!deadline || !esp_timer_is_active(deadline)) return ESP_ERR_INVALID_STATE;
    // Keep the deadline active while the OTA metadata write is in progress.
    ESP_RETURN_ON_ERROR(esp_ota_mark_app_valid_cancel_rollback(), TAG,
                        "Confirming OTA firmware failed");
    const esp_err_t stopped = esp_timer_stop(deadline);
    ESP_RETURN_ON_ERROR(stopped, TAG, "Stopping OTA startup deadline failed");
    ESP_RETURN_ON_ERROR(esp_timer_delete(deadline), TAG,
                        "Deleting OTA startup deadline failed");
    ESP_LOGI(TAG, "OTA firmware confirmed");
    return ESP_OK;
}
