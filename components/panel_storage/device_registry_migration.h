#pragma once

#include <stdbool.h>

#include "panel_storage.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char hardware_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char display_name[PANEL_DEVICE_NAME_MAX + 1];
    char host[PANEL_DEVICE_HOST_MAX + 1];
    uint16_t port;
    bool dashboard_configured;
    char username[PANEL_DEVICE_USERNAME_MAX + 1];
    char password[PANEL_DEVICE_PASSWORD_MAX + 1];
} panel_device_credentials_v2_t;

typedef struct {
    size_t count;
    panel_device_credentials_v2_t devices[PANEL_DEVICE_CREDENTIAL_MAX];
} panel_device_registry_v2_t;

bool panel_device_registry_migrate_v2(
    const panel_device_registry_v2_t *legacy,
    panel_device_registry_t *current);

#ifdef __cplusplus
}
#endif
