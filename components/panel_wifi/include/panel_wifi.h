#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "panel_storage.h"
#include "panel_wifi_state.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_WIFI_SCAN_RESULT_MAX 12
#define PANEL_WIFI_PORTAL_SSID_MAX 32
#define PANEL_WIFI_PORTAL_CODE_MAX 10

typedef struct {
    char ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
    int8_t rssi;
    bool secured;
} panel_wifi_access_point_t;

typedef struct {
    panel_wifi_state_t state;
    uint64_t network_id;
    char detail[48];
    bool portal_active;
    char portal_ssid[PANEL_WIFI_PORTAL_SSID_MAX + 1];
    char portal_code[PANEL_WIFI_PORTAL_CODE_MAX + 1];
    bool scan_complete;
    uint8_t access_point_count;
    panel_wifi_access_point_t access_points[PANEL_WIFI_SCAN_RESULT_MAX];
} panel_wifi_event_t;

typedef struct {
    panel_wifi_state_t state;
    uint32_t reconnect_count;
    panel_wifi_issue_t last_issue;
    uint8_t saved_network_count;
} panel_wifi_diagnostics_t;

esp_err_t panel_wifi_init(void);
// Enables the manager after storage setup and any first-boot checks.
void panel_wifi_start_processing(void);
esp_err_t panel_wifi_request_scan(void);
esp_err_t panel_wifi_request_connect(const char *ssid, const char *password);
esp_err_t panel_wifi_forget(uint64_t expected_network_id);
bool panel_wifi_receive(panel_wifi_event_t *event, TickType_t timeout);
// Zero until the station has an address. An associated scan retains the network ID.
uint64_t panel_wifi_active_network_id(void);
void panel_wifi_get_diagnostics(panel_wifi_diagnostics_t *diagnostics);
// Returns lifetime minimum free stack bytes, or UINT32_MAX before task creation.
uint32_t panel_wifi_task_stack_headroom_bytes(void);

#ifdef __cplusplus
}
#endif
