#pragma once

#include <cstring>
#include "panel_updates.h"

namespace panel_board_catalog {
constexpr const char *variants[] = {
    "ESP8266", "ESP8266-HAN", "ESP32", "ESP32-4M", "ESP32-C3",
    "ESP32-C3-HAN", "ESP32-C6", "ESP32-C6-GENERIC", "ESP32-C6-NANO",
    "ESP32-C6-DEYE", "ESP32-C6-DEYE-8M", "ESP32-C6-DEYE-BENCH",
};
constexpr size_t count = sizeof(variants) / sizeof(variants[0]);

inline size_t find(const char *name)
{
    for (size_t i = 0; i < count; ++i)
        if (std::strcmp(variants[i], name) == 0) return i;
    return count;
}

// Discovery can advertise the same MCU family for several firmware images.
// Only show the icon if every compatible channel confirms a newer release.
inline bool discovery_offer(const char *installed, const char *mcu,
                            const char *(*latest_at)(size_t))
{
    if (!mcu || find(mcu) == count || !panel_board_version_valid(installed)) return false;
    const size_t length = std::strlen(mcu);
    for (size_t i = 0; i < count; ++i) {
        const char *variant = variants[i];
        if (std::strncmp(variant, mcu, length) != 0 ||
            (variant[length] != '\0' && variant[length] != '-')) continue;
        if (!panel_board_release_newer(latest_at(i), installed)) return false;
    }
    return true;
}
}
