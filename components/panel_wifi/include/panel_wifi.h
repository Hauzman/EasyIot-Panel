#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "panel_storage.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_WIFI_SCAN_RESULT_MAX 12

typedef enum {
    PANEL_WIFI_UNCONFIGURED,
    PANEL_WIFI_SCANNING,
    PANEL_WIFI_CONNECTING,
    PANEL_WIFI_ONLINE,
    PANEL_WIFI_RECONNECTING,
    PANEL_WIFI_AUTH_FAILED,
    PANEL_WIFI_FAILED,
} panel_wifi_state_t;

typedef struct {
    char ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
    int8_t rssi;
    bool secured;
} panel_wifi_access_point_t;

typedef struct {
    panel_wifi_state_t state;
    char detail[48];
    uint8_t access_point_count;
    panel_wifi_access_point_t access_points[PANEL_WIFI_SCAN_RESULT_MAX];
} panel_wifi_event_t;

esp_err_t panel_wifi_init(void);
esp_err_t panel_wifi_request_scan(void);
esp_err_t panel_wifi_request_connect(const char *ssid, const char *password);
esp_err_t panel_wifi_forget(void);
bool panel_wifi_receive(panel_wifi_event_t *event, TickType_t timeout);

#ifdef __cplusplus
}
#endif
