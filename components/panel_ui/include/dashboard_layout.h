#pragma once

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

dashboard_layout_t dashboard_layout_for_count(size_t control_count);

#ifdef __cplusplus
}
#endif
