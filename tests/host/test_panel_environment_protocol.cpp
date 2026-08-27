#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

extern "C" {
#include "panel_environment_protocol.h"
}

namespace {
std::vector<uint8_t> frame(uint8_t type, float value)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const uint8_t raw[] = {
        type,
        static_cast<uint8_t>(bits),
        static_cast<uint8_t>(bits >> 8U),
        static_cast<uint8_t>(bits >> 16U),
        static_cast<uint8_t>(bits >> 24U),
    };
    std::vector<uint8_t> encoded(1, 0);
    size_t code_index = 0;
    uint8_t code = 1;
    for (uint8_t byte : raw) {
        if (byte == 0) {
            encoded[code_index] = code;
            code_index = encoded.size();
            encoded.push_back(0);
            code = 1;
        } else {
            encoded.push_back(byte);
            ++code;
        }
    }
    encoded[code_index] = code;
    encoded.push_back(0);
    return encoded;
}

void collect(const panel_environment_reading_t *reading, void *context)
{
    static_cast<std::vector<panel_environment_reading_t> *>(context)
        ->push_back(*reading);
}
}  // namespace

int main()
{
    panel_environment_parser_t parser{};
    std::vector<panel_environment_reading_t> readings;

    const auto temperature = frame(0xB3, 23.5f);
    for (uint8_t byte : temperature)
        panel_environment_parser_feed(&parser, &byte, 1, collect, &readings);
    assert(readings.size() == 1);
    assert(readings[0].kind == PANEL_ENVIRONMENT_TEMPERATURE);
    assert(std::fabs(readings[0].value - 23.5f) < 0.01f);

    const auto humidity = frame(0xB4, 48.0f);
    const auto co2 = frame(0xB2, 721.0f);
    const auto tvoc = frame(0xB5, 92.0f);
    std::vector<uint8_t> combined;
    combined.insert(combined.end(), humidity.begin(), humidity.end());
    combined.insert(combined.end(), co2.begin(), co2.end());
    combined.insert(combined.end(), tvoc.begin(), tvoc.end());
    assert(panel_environment_parser_feed(&parser, combined.data(),
                                         combined.size(), collect,
                                         &readings) == 3);
    assert(readings.size() == 4);
    assert(readings[1].kind == PANEL_ENVIRONMENT_HUMIDITY);
    assert(readings[2].kind == PANEL_ENVIRONMENT_CO2);
    assert(readings[3].kind == PANEL_ENVIRONMENT_TVOC);

    const auto unknown = frame(0xBF, 1.0f);
    const auto invalid_humidity = frame(0xB4, 101.0f);
    const auto non_finite = frame(
        0xB3, std::numeric_limits<float>::quiet_NaN());
    assert(panel_environment_parser_feed(&parser, unknown.data(),
                                         unknown.size(), collect,
                                         &readings) == 0);
    assert(panel_environment_parser_feed(&parser, invalid_humidity.data(),
                                         invalid_humidity.size(), collect,
                                         &readings) == 0);
    assert(panel_environment_parser_feed(&parser, non_finite.data(),
                                         non_finite.size(), collect,
                                         &readings) == 0);

    std::vector<uint8_t> oversized(PANEL_ENVIRONMENT_ENCODED_FRAME_MAX + 5,
                                   0x11);
    oversized.push_back(0);
    oversized.insert(oversized.end(), co2.begin(), co2.end());
    assert(panel_environment_parser_feed(&parser, oversized.data(),
                                         oversized.size(), collect,
                                         &readings) == 1);
    assert(readings.size() == 5);
    assert(readings.back().kind == PANEL_ENVIRONMENT_CO2);

    const uint8_t malformed[] = {0x09, 0xB2, 0x01, 0x00};
    assert(panel_environment_parser_feed(&parser, malformed,
                                         sizeof(malformed), collect,
                                         &readings) == 0);

    char text[24]{};
    assert(panel_environment_format_value(PANEL_ENVIRONMENT_TEMPERATURE,
                                          23.46f, text, sizeof(text)));
    assert(std::strcmp(text, "23.5 C") == 0);
    assert(panel_environment_format_value(PANEL_ENVIRONMENT_TEMPERATURE,
                                          -0.54f, text, sizeof(text)));
    assert(std::strcmp(text, "-0.5 C") == 0);
    assert(panel_environment_format_value(PANEL_ENVIRONMENT_HUMIDITY,
                                          47.6f, text, sizeof(text)));
    assert(std::strcmp(text, "48 %") == 0);
    assert(panel_environment_format_value(PANEL_ENVIRONMENT_CO2,
                                          720.6f, text, sizeof(text)));
    assert(std::strcmp(text, "721 ppm") == 0);
    assert(panel_environment_format_value(PANEL_ENVIRONMENT_TVOC,
                                          91.5f, text, sizeof(text)));
    assert(std::strcmp(text, "92") == 0);
    assert(!panel_environment_format_value(PANEL_ENVIRONMENT_HUMIDITY,
                                           101.0f, text, sizeof(text)));
    assert(!panel_environment_format_value(PANEL_ENVIRONMENT_TVOC,
                                           1.0f, text, 1));

    panel_environment_freshness_t freshness{};
    panel_environment_freshness_note(
        &freshness, PANEL_ENVIRONMENT_TEMPERATURE, 1000);
    panel_environment_freshness_note(
        &freshness, PANEL_ENVIRONMENT_HUMIDITY, 1000);
    panel_environment_freshness_note(&freshness, PANEL_ENVIRONMENT_CO2,
                                     14000);
    panel_environment_freshness_note(&freshness, PANEL_ENVIRONMENT_TVOC,
                                     14000);
    assert(panel_environment_freshness_expire(&freshness, 15999, 15000) == 0);
    const uint32_t external_expired =
        panel_environment_freshness_expire(&freshness, 16000, 15000);
    assert(external_expired ==
           ((UINT32_C(1) << PANEL_ENVIRONMENT_TEMPERATURE) |
            (UINT32_C(1) << PANEL_ENVIRONMENT_HUMIDITY)));
    assert(freshness.stale[PANEL_ENVIRONMENT_TEMPERATURE]);
    assert(freshness.stale[PANEL_ENVIRONMENT_HUMIDITY]);
    assert(!freshness.stale[PANEL_ENVIRONMENT_CO2]);
    assert(!freshness.stale[PANEL_ENVIRONMENT_TVOC]);
    assert(panel_environment_freshness_expire(&freshness, 17000, 15000) == 0);
    panel_environment_freshness_note(
        &freshness, PANEL_ENVIRONMENT_TEMPERATURE, 17000);
    assert(!freshness.stale[PANEL_ENVIRONMENT_TEMPERATURE]);
    assert(freshness.stale[PANEL_ENVIRONMENT_HUMIDITY]);

    panel_environment_health_t health{};
    assert(panel_environment_health_state(&health) ==
           PANEL_ENVIRONMENT_LINK_UNSEEN);
    assert(panel_environment_health_fresh_count(&health) == 0);
    panel_environment_health_note(
        &health, static_cast<panel_environment_kind_t>(
                     PANEL_ENVIRONMENT_KIND_COUNT));
    assert(panel_environment_health_state(&health) ==
           PANEL_ENVIRONMENT_LINK_UNSEEN);
    panel_environment_health_note(&health,
                                  PANEL_ENVIRONMENT_TEMPERATURE);
    panel_environment_health_note(&health, PANEL_ENVIRONMENT_CO2);
    assert(panel_environment_health_state(&health) ==
           PANEL_ENVIRONMENT_LINK_LIVE);
    assert(panel_environment_health_fresh_count(&health) == 2);
    assert(health.accepted_frame_count == 2);
    panel_environment_health_expire(
        &health, UINT32_C(1) << PANEL_ENVIRONMENT_TEMPERATURE);
    assert(panel_environment_health_state(&health) ==
           PANEL_ENVIRONMENT_LINK_LIVE);
    assert(panel_environment_health_fresh_count(&health) == 1);
    panel_environment_health_expire(
        &health, UINT32_C(1) << PANEL_ENVIRONMENT_CO2);
    assert(panel_environment_health_state(&health) ==
           PANEL_ENVIRONMENT_LINK_STALE);
    assert(panel_environment_health_fresh_count(&health) == 0);
    panel_environment_health_note(&health,
                                  PANEL_ENVIRONMENT_TEMPERATURE);
    assert(panel_environment_health_state(&health) ==
           PANEL_ENVIRONMENT_LINK_LIVE);
    assert(panel_environment_health_fresh_count(&health) == 1);
    health.accepted_frame_count = UINT32_MAX;
    panel_environment_health_note(&health, PANEL_ENVIRONMENT_HUMIDITY);
    assert(health.accepted_frame_count == UINT32_MAX);
    panel_environment_health_reset(&health);
    assert(panel_environment_health_state(&health) ==
           PANEL_ENVIRONMENT_LINK_UNSEEN);

    bool valid[PANEL_ENVIRONMENT_KIND_COUNT]{};
    bool stale[PANEL_ENVIRONMENT_KIND_COUNT]{};
    assert(panel_environment_availability(valid, stale) ==
           PANEL_ENVIRONMENT_AVAILABILITY_NONE);
    valid[PANEL_ENVIRONMENT_CO2] = true;
    valid[PANEL_ENVIRONMENT_TVOC] = true;
    assert(panel_environment_availability(valid, stale) ==
           PANEL_ENVIRONMENT_AVAILABILITY_PARTIAL);
    stale[PANEL_ENVIRONMENT_CO2] = true;
    stale[PANEL_ENVIRONMENT_TVOC] = true;
    assert(panel_environment_availability(valid, stale) ==
           PANEL_ENVIRONMENT_AVAILABILITY_STALE);
    valid[PANEL_ENVIRONMENT_TEMPERATURE] = true;
    valid[PANEL_ENVIRONMENT_HUMIDITY] = true;
    stale[PANEL_ENVIRONMENT_TEMPERATURE] = false;
    stale[PANEL_ENVIRONMENT_HUMIDITY] = false;
    assert(panel_environment_availability(valid, stale) ==
           PANEL_ENVIRONMENT_AVAILABILITY_PARTIAL);
    stale[PANEL_ENVIRONMENT_CO2] = false;
    stale[PANEL_ENVIRONMENT_TVOC] = false;
    assert(panel_environment_availability(valid, stale) ==
           PANEL_ENVIRONMENT_AVAILABILITY_LOCAL);
    assert(panel_environment_availability(nullptr, stale) ==
           PANEL_ENVIRONMENT_AVAILABILITY_NONE);
    return 0;
}
