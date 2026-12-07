#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_UPDATE_VERSION_SIZE 32
#define PANEL_UPDATE_MAX_RESPONSE (24 * 1024)
#define PANEL_UPDATE_URL_SIZE 256

typedef enum {
    PANEL_UPDATE_IDLE,
    PANEL_UPDATE_CHECKING,
    PANEL_UPDATE_NEWER,
    PANEL_UPDATE_CURRENT,
    PANEL_UPDATE_AHEAD,
    PANEL_UPDATE_NO_RELEASE,
    PANEL_UPDATE_INVALID_RELEASE,
    PANEL_UPDATE_CLOCK_UNSET,
    PANEL_UPDATE_UNAVAILABLE,
    PANEL_UPDATE_DOWNLOADING,
    PANEL_UPDATE_VERIFYING,
    PANEL_UPDATE_RESTARTING,
    PANEL_UPDATE_INSTALL_FAILED,
} panel_update_state_t;

typedef struct {
    panel_update_state_t state;
    char version[PANEL_UPDATE_VERSION_SIZE];
    bool preview;
    char asset_url[PANEL_UPDATE_URL_SIZE];
    unsigned percent;
} panel_update_result_t;

bool panel_update_is_newer(const char *candidate, const char *installed);
panel_update_result_t panel_update_parse_release(
    const char *response, size_t length, const char *installed);

#ifdef ESP_PLATFORM
// Blocking HTTPS metadata request for a worker task.
panel_update_result_t panel_update_check(const char *installed);
bool panel_update_can_install(void);
typedef void (*panel_update_report_t)(const panel_update_result_t *result);
bool panel_update_install(panel_update_result_t *release, panel_update_report_t report);
#endif

#ifdef __cplusplus
}
#endif
