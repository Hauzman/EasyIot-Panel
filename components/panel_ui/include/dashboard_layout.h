#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t columns;
    uint8_t rows;
    uint16_t origin_x;
    uint16_t origin_y;
    uint16_t tile_width;
    uint16_t tile_height;
    uint16_t horizontal_gap;
    uint16_t vertical_gap;
} dashboard_layout_t;

enum { PANEL_DASHBOARD_ENVIRONMENT_Y = 354 };

dashboard_layout_t dashboard_layout_for_count(size_t control_count);
bool dashboard_layout_move_slot(uint8_t *slots, size_t count,
                                size_t moved_index, uint8_t target_slot);

#ifdef __cplusplus
}
#endif
