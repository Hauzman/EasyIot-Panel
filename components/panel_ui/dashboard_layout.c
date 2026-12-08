#include "dashboard_layout.h"

dashboard_layout_t dashboard_layout_for_count(size_t control_count)
{
    (void)control_count;
    return (dashboard_layout_t){
        .columns = 3,
        .rows = 3,
        .origin_x = 10,
        .origin_y = 90,
        .tile_width = 148,
        .tile_height = 80,
        .horizontal_gap = 8,
        .vertical_gap = 8,
    };
}

uint8_t dashboard_layout_slot_at(int32_t x, int32_t y)
{
    const dashboard_layout_t grid = dashboard_layout_for_count(9);
    const int32_t pitch_x = grid.tile_width + grid.horizontal_gap;
    const int32_t pitch_y = grid.tile_height + grid.vertical_gap;
    // Divide the gaps halfway between adjacent tiles.
    x = x - grid.origin_x + grid.horizontal_gap / 2;
    y = y - grid.origin_y + grid.vertical_gap / 2;
    if (x < 0 || y < 0 || x >= grid.columns * pitch_x || y >= grid.rows * pitch_y)
        return 0;
    return (uint8_t)(1 + (y / pitch_y) * grid.columns + x / pitch_x);
}

bool dashboard_layout_move_slot(uint8_t *slots, size_t count,
                                size_t moved_index, uint8_t target_slot)
{
    if (!slots || count > 9 || moved_index >= count || target_slot == 0 ||
        target_slot > 9)
        return false;
    bool occupied[9] = {false};
    for (size_t index = 0; index < count; ++index) {
        if (slots[index] == 0 || slots[index] > 9 ||
            occupied[slots[index] - 1])
            return false;
        occupied[slots[index] - 1] = true;
    }
    const uint8_t previous_slot = slots[moved_index];
    if (previous_slot == target_slot) return true;
    for (size_t index = 0; index < count; ++index)
        if (index != moved_index && slots[index] == target_slot) {
            slots[index] = previous_slot;
            break;
        }
    slots[moved_index] = target_slot;
    return true;
}
