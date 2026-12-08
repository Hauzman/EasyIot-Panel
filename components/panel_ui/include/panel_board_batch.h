#pragma once

#include "panel_ui.h"
#include "lvgl.h"

bool panel_board_batch_active(void);
bool panel_board_batch_check_pending(void);
void panel_board_batch_open(const panel_ui_actions_t *actions, panel_board_lookup_t lookup,
                            void (*start_check)(void), lv_event_cb_t back);
