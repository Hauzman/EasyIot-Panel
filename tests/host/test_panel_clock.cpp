#include <cstdlib>
#include <cstring>
#include <iostream>

extern "C" {
#include "panel_clock.h"
}

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

int main()
{
    char text[PANEL_CLOCK_TEXT_SIZE] = {};
    require(!panel_clock_format(0, text),
            "an unset ESP clock must not be presented as real time");
    require(std::strcmp(text, "--:--") == 0,
            "an unset clock must have an explicit placeholder");

    setenv("TZ", "UTC0", 1);
    tzset();
    require(panel_clock_format(1704112496, text),
            "a valid locally supplied time must format successfully");
    require(std::strcmp(text, "12:34") == 0,
            "the clock must format a zero-padded 24-hour value");
    return 0;
}
