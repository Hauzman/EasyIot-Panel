#pragma once

#include <stdbool.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_WIFI_SSID_MAX_LEN 32
#define PANEL_WIFI_PASSWORD_MAX_LEN 64

typedef struct {
    char ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
    char password[PANEL_WIFI_PASSWORD_MAX_LEN + 1];
} panel_wifi_credentials_t;

esp_err_t panel_storage_init(void);
esp_err_t panel_storage_load_wifi(panel_wifi_credentials_t *credentials,
                                  bool *found);
esp_err_t panel_storage_save_wifi(const panel_wifi_credentials_t *credentials);
esp_err_t panel_storage_clear_wifi(void);

#ifdef __cplusplus
}
#endif
