#pragma once

#include "panel_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void (*scan_requested)(void *context);
    void (*connect_requested)(const char *ssid, const char *password,
                              void *context);
    void (*forget_requested)(void *context);
    void *context;
} panel_ui_actions_t;

void panel_ui_create_wifi_setup(const panel_ui_actions_t *actions);
void panel_ui_apply_wifi_event(const panel_wifi_event_t *event);

#ifdef __cplusplus
}
#endif
