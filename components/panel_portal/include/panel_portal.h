#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_PORTAL_NETWORK_MAX 12
#define PANEL_PORTAL_NETWORK_SSID_MAX 32

typedef struct {
    char ssid[PANEL_PORTAL_NETWORK_SSID_MAX + 1];
    int8_t rssi;
    bool secured;
} panel_portal_network_t;

typedef esp_err_t (*panel_portal_submit_fn)(const char *ssid,
                                            const char *password,
                                            void *context);

typedef struct {
    uint32_t ap_ipv4;
    uint32_t ap_netmask;
    panel_portal_submit_fn submit;
    void *context;
    uint8_t network_count;
    panel_portal_network_t networks[PANEL_PORTAL_NETWORK_MAX];
} panel_portal_config_t;

typedef enum {
    PANEL_PORTAL_READY = 0,
    PANEL_PORTAL_CONNECTING,
    PANEL_PORTAL_AUTH_FAILED,
    PANEL_PORTAL_CONNECT_FAILED,
} panel_portal_status_t;

esp_err_t panel_portal_start(const panel_portal_config_t *config);
void panel_portal_stop(void);
bool panel_portal_active(void);
void panel_portal_set_status(panel_portal_status_t status);

#ifdef __cplusplus
}
#endif
