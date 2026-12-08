#include "panel_board_batch_policy.h"

#include <string.h>

bool panel_batch_advance(panel_batch_row_t *rows, size_t count, panel_board_lookup_t lookup,
                         panel_ui_board_update_state_t (*status)(const char *id),
                         bool (*request)(const char *id, const char *installed,
                                         const char *target, const char *expected_variant))
{
    for (size_t i = 0; i < count; ++i) {
        panel_batch_row_t *row = &rows[i];
        if (row->step == PANEL_BATCH_VERIFYING) {
            switch (status(row->id)) {
            case PANEL_UI_BOARD_UPDATE_UPDATED: row->step = PANEL_BATCH_UPDATED; break;
            case PANEL_UI_BOARD_UPDATE_FAILED: row->step = PANEL_BATCH_FAILED; break;
            case PANEL_UI_BOARD_UPDATE_VERIFYING:
            case PANEL_UI_BOARD_UPDATE_SENDING: return true;
            default:
                row->step = PANEL_BATCH_UNCONFIRMED;
                // A timed-out board can still be installing. Stop before starting another.
                for (size_t j = i + 1; j < count; ++j)
                    if (rows[j].step == PANEL_BATCH_QUEUED) rows[j].step = PANEL_BATCH_SKIPPED;
                return false;
            }
        }
        if (row->step != PANEL_BATCH_QUEUED) continue;
        panel_board_check_offer_t now = {0};
        if (lookup(row->id, &now, false) != PANEL_BOARD_CHECK_AVAILABLE ||
            strcmp(now.firmware.variant, row->offer.firmware.variant) ||
            strcmp(now.firmware.installed, row->offer.firmware.installed) ||
            strcmp(now.target, row->offer.target)) {
            row->step = PANEL_BATCH_SKIPPED;
            continue;
        }
        if (request(row->id, now.firmware.installed, now.target, row->offer.firmware.variant)) {
            row->step = PANEL_BATCH_VERIFYING;
            return true;
        }
        row->step = PANEL_BATCH_FAILED;
    }
    return false;
}
