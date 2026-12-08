#pragma once

#include "panel_ui_policy.h"
#include "panel_storage.h"
#include "panel_updates.h"

typedef enum {
    PANEL_BOARD_CHECK_OFFLINE, PANEL_BOARD_CHECK_DISCOVERING, PANEL_BOARD_CHECK_PENDING, PANEL_BOARD_CHECK_UNAVAILABLE,
    PANEL_BOARD_CHECK_UNSUPPORTED, PANEL_BOARD_CHECK_CURRENT, PANEL_BOARD_CHECK_AVAILABLE
} panel_board_check_t;

typedef struct {
    easyiot_board_firmware_t firmware;
    char target[PANEL_UPDATE_VERSION_SIZE];
} panel_board_check_offer_t;

typedef panel_board_check_t (*panel_board_lookup_t)(const char *id, panel_board_check_offer_t *offer,
                                                    bool first_check);

typedef enum {
    PANEL_BATCH_REVIEW, PANEL_BATCH_QUEUED, PANEL_BATCH_VERIFYING, PANEL_BATCH_UPDATED, PANEL_BATCH_FAILED, PANEL_BATCH_UNCONFIRMED, PANEL_BATCH_SKIPPED
} panel_batch_step_t;

typedef struct {
    char id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];
    char name[PANEL_DEVICE_NAME_MAX + 1];
    panel_board_check_offer_t offer;
    panel_board_check_t check;
    panel_batch_step_t step;
    bool checked;
} panel_batch_row_t;

#ifdef __cplusplus
extern "C" {
#endif

bool panel_batch_advance(panel_batch_row_t *rows, size_t count, panel_board_lookup_t lookup,
                         panel_ui_board_update_state_t (*status)(const char *id),
                         bool (*request)(const char *id, const char *installed,
                                         const char *target, const char *expected_variant));

#ifdef __cplusplus
}
#endif
