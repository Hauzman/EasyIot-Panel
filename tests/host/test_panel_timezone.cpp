#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>

#include "panel_time.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static int local_hour(panel_timezone_t timezone, std::time_t timestamp)
{
    require(setenv("TZ", panel_timezone_posix(timezone), 1) == 0,
            "test timezone must be accepted by the host C library");
    tzset();
    std::tm local{};
    require(localtime_r(&timestamp, &local) != nullptr,
            "test timestamp must convert to local time");
    return local.tm_hour;
}

int main()
{
    for (unsigned index = 0; index < PANEL_TIMEZONE_COUNT; ++index) {
        const auto timezone = static_cast<panel_timezone_t>(index);
        require(panel_timezone_valid(timezone),
                "every published timezone must be valid");
        require(panel_timezone_label(timezone) &&
                    panel_timezone_label(timezone)[0],
                "every timezone must have a user-facing label");
        require(panel_timezone_posix(timezone) &&
                    panel_timezone_posix(timezone)[0],
                "every timezone must have a POSIX rule");
    }
    require(!panel_timezone_valid(
                static_cast<panel_timezone_t>(PANEL_TIMEZONE_COUNT)),
            "the first out-of-range timezone must be rejected");
    require(panel_timezone_label(
                static_cast<panel_timezone_t>(PANEL_TIMEZONE_COUNT)) == nullptr,
            "invalid timezone labels must fail closed");

    constexpr std::time_t winter_utc = 1704110400;  // 2024-01-01 12:00 UTC
    constexpr std::time_t summer_utc = 1719835200;  // 2024-07-01 12:00 UTC
    require(local_hour(PANEL_TIMEZONE_UTC, winter_utc) == 12,
            "UTC must not offset winter time");
    require(local_hour(PANEL_TIMEZONE_BUCHAREST, winter_utc) == 14 &&
                local_hour(PANEL_TIMEZONE_BUCHAREST, summer_utc) == 15,
            "Bucharest must apply current EET/EEST daylight rules");
    require(local_hour(PANEL_TIMEZONE_LONDON, winter_utc) == 12 &&
                local_hour(PANEL_TIMEZONE_LONDON, summer_utc) == 13,
            "London must apply current GMT/BST daylight rules");
    require(local_hour(PANEL_TIMEZONE_NEW_YORK, winter_utc) == 7 &&
                local_hour(PANEL_TIMEZONE_NEW_YORK, summer_utc) == 8,
            "New York must apply current EST/EDT daylight rules");
    return 0;
}
