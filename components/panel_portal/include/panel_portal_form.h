#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PANEL_PORTAL_FORM_MAX = 256,
    PANEL_PORTAL_SSID_MAX = 32,
    PANEL_PORTAL_PASSWORD_MAX = 64,
};

typedef struct {
    char ssid[PANEL_PORTAL_SSID_MAX + 1];
    char password[PANEL_PORTAL_PASSWORD_MAX + 1];
} panel_portal_credentials_t;

bool panel_portal_parse_form(const char *body, size_t length,
                             panel_portal_credentials_t *credentials);
void panel_portal_clear_credentials(panel_portal_credentials_t *credentials);

#ifdef __cplusplus
}
#endif
