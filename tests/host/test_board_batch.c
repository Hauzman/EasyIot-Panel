#include "panel_board_batch_policy.h"

#include <assert.h>
#include <string.h>

static const panel_board_check_offer_t original = {
    .firmware = {.installed = "9.248", .variant = "ESP8266"}, .target = "9.249",
};
static panel_board_check_offer_t reported;
static panel_board_check_t availability;
static panel_ui_board_update_state_t response;
static unsigned sends;
static char last_id[PANEL_DEVICE_HARDWARE_ID_MAX + 1];

static panel_board_check_t lookup(const char *id, panel_board_check_offer_t *offer, bool first)
{
    assert(id && !first);
    *offer = reported;
    return availability;
}

static panel_ui_board_update_state_t status(const char *id)
{
    assert(strcmp(id, last_id) == 0);
    return response;
}

static bool request(const char *id, const char *installed, const char *target, const char *variant)
{
    assert(!strcmp(installed, original.firmware.installed));
    assert(!strcmp(target, original.target));
    assert(!strcmp(variant, original.firmware.variant));
    assert(response != PANEL_UI_BOARD_UPDATE_SENDING && response != PANEL_UI_BOARD_UPDATE_VERIFYING);
    ++sends;
    strcpy(last_id, id);
    response = PANEL_UI_BOARD_UPDATE_SENDING;
    return true;
}

static bool advance(panel_batch_row_t rows[2])
{
    return panel_batch_advance(rows, 2, lookup, status, request);
}

int main(void)
{
    enum { NORMAL, TIMEOUT, CHANGED_TARGET, CHANGED_VARIANT, CHANGED_INSTALLED, OFFLINE, REJECTED };
    for (unsigned scenario = NORMAL; scenario <= REJECTED; ++scenario) {
        panel_batch_row_t rows[2] = {
            {.id = "alpha", .step = PANEL_BATCH_QUEUED},
            {.id = "beta", .step = PANEL_BATCH_QUEUED},
        };
        rows[0].offer = rows[1].offer = reported = original;
        sends = 0;
        availability = PANEL_BOARD_CHECK_AVAILABLE;
        response = PANEL_UI_BOARD_UPDATE_IDLE;
        assert(advance(rows) && sends == 1 && !strcmp(last_id, "alpha"));
        assert(advance(rows) && sends == 1);
        response = PANEL_UI_BOARD_UPDATE_VERIFYING;
        assert(advance(rows) && sends == 1);

        response = PANEL_UI_BOARD_UPDATE_UPDATED;
        switch (scenario) {
        case TIMEOUT: response = PANEL_UI_BOARD_UPDATE_UNCONFIRMED; break;
        case CHANGED_TARGET: strcpy(reported.target, "9.250"); break;
        case CHANGED_VARIANT: strcpy(reported.firmware.variant, "ESP32"); break;
        case CHANGED_INSTALLED: strcpy(reported.firmware.installed, "9.246"); break;
        case OFFLINE: availability = PANEL_BOARD_CHECK_OFFLINE; break;
        case REJECTED: response = PANEL_UI_BOARD_UPDATE_FAILED; break;
        }
        if (scenario == NORMAL || scenario == REJECTED) {
            assert(advance(rows) && sends == 2 && !strcmp(last_id, "beta"));
            assert(rows[0].step == (scenario == NORMAL ? PANEL_BATCH_UPDATED : PANEL_BATCH_FAILED));
            response = PANEL_UI_BOARD_UPDATE_UPDATED;
            assert(!advance(rows) && rows[1].step == PANEL_BATCH_UPDATED);
        } else {
            assert(!advance(rows) && sends == 1 && rows[1].step == PANEL_BATCH_SKIPPED);
            assert(rows[0].step == (scenario == TIMEOUT ? PANEL_BATCH_UNCONFIRMED : PANEL_BATCH_UPDATED));
        }
    }
}
