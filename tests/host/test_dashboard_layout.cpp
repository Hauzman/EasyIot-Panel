#include <cstdio>
#include <cstdlib>

#include "dashboard_layout.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    const dashboard_layout_t four = dashboard_layout_for_count(4);
    require(four.columns == 3 && four.rows == 3,
            "four controls must retain the fixed three-column grid");
    require(four.origin_x == 10 && four.origin_y == 90,
            "dashboard grid must leave room for the Home heading");
    require(four.tile_width == 148 && four.tile_height == 80,
            "home cards must use the compact fixed tile size");

    const dashboard_layout_t nine = dashboard_layout_for_count(9);
    require(nine.columns == 3 && nine.rows == 3,
            "nine controls must use the fixed three-by-three grid");
    require(nine.tile_width == 148 && nine.tile_height == 80,
            "tile dimensions must not change with control count");

    const dashboard_layout_t one = dashboard_layout_for_count(1);
    require(one.tile_width == nine.tile_width &&
                one.tile_height == nine.tile_height,
            "one control must not expand automatically");
    const unsigned right = nine.origin_x +
                           nine.columns * nine.tile_width +
                           (nine.columns - 1) * nine.horizontal_gap;
    const unsigned bottom = nine.origin_y +
                            nine.rows * nine.tile_height +
                            (nine.rows - 1) * nine.vertical_gap;
    require(right <= 480 && bottom + 8 <= PANEL_DASHBOARD_ENVIRONMENT_Y,
            "all nine controls must leave space above the sensor card");
    require(nine.tile_width >= 44 && nine.tile_height >= 44,
            "every control must remain a touch-safe target");

    uint8_t slots[] = {1, 2, 3, 4, 5};
    require(dashboard_layout_move_slot(slots, 5, 4, 9) &&
                slots[4] == 9 && slots[0] == 1,
            "a control must move directly into an empty fixed cell");
    require(dashboard_layout_move_slot(slots, 5, 4, 1) &&
                slots[4] == 1 && slots[0] == 9,
            "dropping on an occupied cell must swap both positions");
    uint8_t corrupt[] = {1, 1};
    require(!dashboard_layout_move_slot(corrupt, 2, 0, 5),
            "duplicate runtime positions must fail closed");
    require(!dashboard_layout_move_slot(slots, 5, 0, 10),
            "an out-of-grid destination must fail closed");
    return 0;
}
