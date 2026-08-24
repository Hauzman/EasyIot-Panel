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
    require(four.columns == 3 && four.rows == 2,
            "four controls must retain the fixed three-by-two grid");
    require(four.origin_x == 10 && four.origin_y == 105,
            "dashboard grid must start below the shared header and status row");
    require(four.tile_width == 148 && four.tile_height == 88,
            "trial tiles must use the requested seventy-percent size");

    const dashboard_layout_t six = dashboard_layout_for_count(6);
    require(six.columns == 3 && six.rows == 2,
            "six controls must use the same three-by-two grid");
    require(six.tile_width == 148 && six.tile_height == 88,
            "tile dimensions must not change with control count");

    const dashboard_layout_t one = dashboard_layout_for_count(1);
    require(one.tile_width == six.tile_width &&
                one.tile_height == six.tile_height,
            "one control must not expand automatically");
    const unsigned right = six.origin_x +
                           six.columns * six.tile_width +
                           (six.columns - 1) * six.horizontal_gap;
    const unsigned bottom = six.origin_y +
                            six.rows * six.tile_height +
                            (six.rows - 1) * six.vertical_gap;
    require(right <= 480 && bottom <= 480,
            "all six controls must remain inside the 480x480 display");
    require(six.tile_width >= 44 && six.tile_height >= 44,
            "every control must remain a touch-safe target");
    return 0;
}
