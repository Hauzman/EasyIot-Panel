#include "dashboard_layout.h"

dashboard_layout_t dashboard_layout_for_count(size_t control_count)
{
    (void)control_count;
    return (dashboard_layout_t){
        .columns = 3,
        .rows = 2,
        .origin_x = 10,
        .origin_y = 105,
        .tile_width = 148,
        .tile_height = 88,
        .horizontal_gap = 8,
        .vertical_gap = 8,
    };
}
