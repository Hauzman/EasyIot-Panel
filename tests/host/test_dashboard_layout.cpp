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
    require(four.origin_x == 10 && four.origin_y == 68,
            "dashboard grid must start directly below the compact header");
    require(four.tile_width == 148 && four.tile_height == 88,
            "trial tiles must use the requested seventy-percent size");

    const dashboard_layout_t nine = dashboard_layout_for_count(9);
    require(nine.columns == 3 && nine.rows == 3,
            "nine controls must use the fixed three-by-three grid");
    require(nine.tile_width == 148 && nine.tile_height == 88,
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
    require(right <= 480 && bottom <= 480,
            "all nine controls must remain inside the 480x480 display");
    require(nine.tile_width >= 44 && nine.tile_height >= 44,
            "every control must remain a touch-safe target");
    return 0;
}
