#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_WIFI_SSID_MAX_LEN 32
#define PANEL_WIFI_PASSWORD_MAX_LEN 64
#define PANEL_WIFI_CREDENTIAL_MAX 4

typedef struct {
    char ssid[PANEL_WIFI_SSID_MAX_LEN + 1];
    char password[PANEL_WIFI_PASSWORD_MAX_LEN + 1];
} panel_wifi_credentials_t;

typedef struct {
    uint8_t count;
    uint8_t reserved[3];
    panel_wifi_credentials_t networks[PANEL_WIFI_CREDENTIAL_MAX];
} panel_wifi_registry_t;

bool panel_wifi_credentials_valid(const panel_wifi_credentials_t *credentials);
bool panel_wifi_registry_valid(const panel_wifi_registry_t *registry);
bool panel_wifi_registry_upsert(const panel_wifi_registry_t *current,
                                const panel_wifi_credentials_t *credentials,
                                panel_wifi_registry_t *updated);
bool panel_wifi_registry_remove(const panel_wifi_registry_t *current,
                                const char *ssid,
                                panel_wifi_registry_t *updated,
                                bool *removed);
int panel_wifi_registry_select_visible(
    const panel_wifi_registry_t *registry,
    const char *const visible_ssids[], const int8_t visible_rssi[],
    size_t visible_count, const char *rejected_ssid);

#ifdef __cplusplus
}
#endif
