#include <cstring>

#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "panel_platform.h"
#include "panel_ui.h"
#include "panel_wifi.h"

namespace {
constexpr char kTag[] = "easyiot_panel";

void show_request_error(const char *detail)
{
    panel_wifi_event_t event{};
    event.state = PANEL_WIFI_FAILED;
    std::strncpy(event.detail, detail, sizeof(event.detail) - 1);
    panel_ui_apply_wifi_event(&event);
}

void scan_requested(void *)
{
    if (panel_wifi_request_scan() != ESP_OK) {
        show_request_error("Scan request queue is full");
    }
}

void connect_requested(const char *ssid, const char *password, void *)
{
    if (panel_wifi_request_connect(ssid, password) != ESP_OK) {
        show_request_error("Connect request was rejected");
    }
}

void forget_requested(void *)
{
    if (panel_wifi_forget() != ESP_OK) {
        show_request_error("Forget request queue is full");
    }
}

void ui_event_task(void *)
{
    panel_wifi_event_t event;
    for (;;) {
        if (!panel_wifi_receive(&event, portMAX_DELAY)) {
            continue;
        }
        panel_platform_lock();
        panel_ui_apply_wifi_event(&event);
        panel_platform_unlock();
    }
}
}  // namespace

extern "C" void app_main(void)
{
    ESP_LOGI(kTag, "Starting local Wi-Fi setup");
    ESP_ERROR_CHECK(panel_platform_init());

    const panel_ui_actions_t actions = {
        .scan_requested = scan_requested,
        .connect_requested = connect_requested,
        .forget_requested = forget_requested,
        .context = nullptr,
    };
    panel_platform_lock();
    panel_ui_create_wifi_setup(&actions);
    panel_platform_unlock();

    ESP_ERROR_CHECK(panel_wifi_init());
    const BaseType_t created =
        xTaskCreate(ui_event_task, "ui_events", 4096, nullptr, 4, nullptr);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_LOGI(kTag, "Wi-Fi setup UI ready");
}
