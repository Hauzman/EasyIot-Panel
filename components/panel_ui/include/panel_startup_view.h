#pragma once

#include "panel_startup.h"

void panel_startup_view_create(const char *firmware_version);
void panel_startup_view_apply(panel_startup_stage_t stage);
void panel_startup_view_reset(void);
