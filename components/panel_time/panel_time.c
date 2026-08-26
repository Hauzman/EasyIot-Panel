#include "panel_time.h"

#include <stdlib.h>
#include <time.h>

#include "esp_check.h"
#include "esp_netif_sntp.h"

static const char *TAG = "panel_time";

esp_err_t panel_time_set_timezone(panel_timezone_t timezone)
{
    const char *rule = panel_timezone_posix(timezone);
    if (!rule) return ESP_ERR_INVALID_ARG;
    if (setenv("TZ", rule, 1) != 0) return ESP_ERR_NO_MEM;
    tzset();
    return ESP_OK;
}

esp_err_t panel_time_init(panel_timezone_t timezone)
{
    ESP_RETURN_ON_ERROR(panel_time_set_timezone(timezone), TAG,
                        "Applying timezone failed");

    // Clock synchronization is optional infrastructure. It never waits for a
    // response and cannot block Wi-Fi, discovery, SSE, or local commands.
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    config.wait_for_sync = false;
    config.smooth_sync = false;
    return esp_netif_sntp_init(&config);
}
