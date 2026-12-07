#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_UPDATE_VERSION_SIZE 32
#define PANEL_UPDATE_MAX_RESPONSE (24 * 1024)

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
} panel_update_state_t;

typedef struct {
    panel_update_state_t state;
    char version[PANEL_UPDATE_VERSION_SIZE];
    bool preview;
} panel_update_result_t;

panel_update_result_t panel_update_parse_release(
    const char *response, size_t length, const char *installed);

#ifdef ESP_PLATFORM
// Blocking HTTPS metadata request for a worker task.
panel_update_result_t panel_update_check(const char *installed);
#endif

#ifdef __cplusplus
}
#endif
