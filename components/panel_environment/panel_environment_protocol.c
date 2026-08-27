#include "panel_environment_protocol.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
    PACKET_SCD41_CO2 = 0xB2,
    PACKET_AHT20_TEMPERATURE = 0xB3,
    PACKET_AHT20_HUMIDITY = 0xB4,
    PACKET_TVOC_INDEX = 0xB5,
    DECODED_FRAME_SIZE = 5,
};

static bool decode_cobs(const uint8_t *encoded, size_t encoded_length,
                        uint8_t *decoded, size_t decoded_capacity,
                        size_t *decoded_length)
{
    if (!encoded || !decoded || !decoded_length || encoded_length == 0)
        return false;
    size_t source = 0;
    size_t target = 0;
    while (source < encoded_length) {
        const uint8_t code = encoded[source++];
        if (code == 0) return false;
        const size_t copied = (size_t)code - 1U;
        if (copied > encoded_length - source ||
            copied > decoded_capacity - target)
            return false;
        if (copied > 0) {
            memcpy(decoded + target, encoded + source, copied);
            source += copied;
            target += copied;
        }
        if (code != 0xFF && source < encoded_length) {
            if (target >= decoded_capacity) return false;
            decoded[target++] = 0;
        }
    }
    *decoded_length = target;
    return true;
}

static bool reading_in_range(panel_environment_kind_t kind, float value)
{
    if (!isfinite(value)) return false;
    switch (kind) {
    case PANEL_ENVIRONMENT_TEMPERATURE:
        return value >= -40.0f && value <= 125.0f;
    case PANEL_ENVIRONMENT_HUMIDITY:
        return value >= 0.0f && value <= 100.0f;
    case PANEL_ENVIRONMENT_CO2:
        return value >= 0.0f && value <= 100000.0f;
    case PANEL_ENVIRONMENT_TVOC:
        return value >= 0.0f && value <= 1000.0f;
    default:
        return false;
    }
}

bool panel_environment_format_value(panel_environment_kind_t kind, float value,
                                    char *text, size_t capacity)
{
    if (!text || capacity == 0 || !reading_in_range(kind, value)) return false;

    int written = -1;
    if (kind == PANEL_ENVIRONMENT_TEMPERATURE) {
        const int tenths = (int)(value * 10.0f +
                                 (value >= 0.0f ? 0.5f : -0.5f));
        const unsigned magnitude =
            (unsigned)(tenths < 0 ? -tenths : tenths);
        written = snprintf(text, capacity, "%s%u.%u C",
                           tenths < 0 ? "-" : "", magnitude / 10U,
                           magnitude % 10U);
    } else {
        const unsigned rounded = (unsigned)(value + 0.5f);
        if (kind == PANEL_ENVIRONMENT_HUMIDITY)
            written = snprintf(text, capacity, "%u %%", rounded);
        else if (kind == PANEL_ENVIRONMENT_CO2)
            written = snprintf(text, capacity, "%u ppm", rounded);
        else
            written = snprintf(text, capacity, "%u", rounded);
    }
    return written >= 0 && (size_t)written < capacity;
}

void panel_environment_freshness_reset(
    panel_environment_freshness_t *freshness)
{
    if (freshness) memset(freshness, 0, sizeof(*freshness));
}

void panel_environment_freshness_note(
    panel_environment_freshness_t *freshness,
    panel_environment_kind_t kind, uint64_t now_ms)
{
    if (!freshness || (unsigned)kind >= PANEL_ENVIRONMENT_KIND_COUNT) return;
    freshness->updated_ms[kind] = now_ms;
    freshness->seen[kind] = true;
    freshness->stale[kind] = false;
}

uint32_t panel_environment_freshness_expire(
    panel_environment_freshness_t *freshness, uint64_t now_ms,
    uint64_t timeout_ms)
{
    if (!freshness || timeout_ms == 0) return 0;
    uint32_t expired = 0;
    for (unsigned index = 0; index < PANEL_ENVIRONMENT_KIND_COUNT; ++index) {
        if (!freshness->seen[index] || freshness->stale[index]) continue;
        const uint64_t age = now_ms >= freshness->updated_ms[index]
                                 ? now_ms - freshness->updated_ms[index]
                                 : 0;
        if (age < timeout_ms) continue;
        freshness->stale[index] = true;
        expired |= UINT32_C(1) << index;
    }
    return expired;
}

void panel_environment_health_reset(panel_environment_health_t *health)
{
    if (health) memset(health, 0, sizeof(*health));
}

void panel_environment_health_note(panel_environment_health_t *health,
                                   panel_environment_kind_t kind)
{
    if (!health || (unsigned)kind >= PANEL_ENVIRONMENT_KIND_COUNT) return;
    const uint32_t bit = UINT32_C(1) << kind;
    health->observed_mask |= bit;
    health->fresh_mask |= bit;
    if (health->accepted_frame_count < UINT32_MAX)
        ++health->accepted_frame_count;
}

void panel_environment_health_expire(panel_environment_health_t *health,
                                     uint32_t expired_mask)
{
    if (!health) return;
    const uint32_t valid_mask =
        (UINT32_C(1) << PANEL_ENVIRONMENT_KIND_COUNT) - 1U;
    health->fresh_mask &= ~(expired_mask & valid_mask);
}

panel_environment_link_state_t panel_environment_health_state(
    const panel_environment_health_t *health)
{
    if (!health || health->observed_mask == 0)
        return PANEL_ENVIRONMENT_LINK_UNSEEN;
    return health->fresh_mask != 0 ? PANEL_ENVIRONMENT_LINK_LIVE
                                   : PANEL_ENVIRONMENT_LINK_STALE;
}

uint8_t panel_environment_health_fresh_count(
    const panel_environment_health_t *health)
{
    if (!health) return 0;
    uint32_t mask = health->fresh_mask;
    uint8_t count = 0;
    while (mask != 0) {
        count += (uint8_t)(mask & 1U);
        mask >>= 1U;
    }
    return count;
}

panel_environment_availability_t panel_environment_availability(
    const bool valid[PANEL_ENVIRONMENT_KIND_COUNT],
    const bool stale[PANEL_ENVIRONMENT_KIND_COUNT])
{
    if (!valid || !stale) return PANEL_ENVIRONMENT_AVAILABILITY_NONE;
    unsigned observed = 0;
    unsigned fresh = 0;
    for (unsigned index = 0; index < PANEL_ENVIRONMENT_KIND_COUNT; ++index) {
        if (!valid[index]) continue;
        ++observed;
        if (!stale[index]) ++fresh;
    }
    if (observed == 0) return PANEL_ENVIRONMENT_AVAILABILITY_NONE;
    if (fresh == 0) return PANEL_ENVIRONMENT_AVAILABILITY_STALE;
    if (fresh < PANEL_ENVIRONMENT_KIND_COUNT)
        return PANEL_ENVIRONMENT_AVAILABILITY_PARTIAL;
    return PANEL_ENVIRONMENT_AVAILABILITY_LOCAL;
}

static bool parse_frame(const uint8_t *encoded, size_t length,
                        panel_environment_reading_t *reading)
{
    uint8_t decoded[DECODED_FRAME_SIZE];
    size_t decoded_length = 0;
    if (!decode_cobs(encoded, length, decoded, sizeof(decoded),
                     &decoded_length) ||
        decoded_length != sizeof(decoded))
        return false;

    switch (decoded[0]) {
    case PACKET_AHT20_TEMPERATURE:
        reading->kind = PANEL_ENVIRONMENT_TEMPERATURE;
        break;
    case PACKET_AHT20_HUMIDITY:
        reading->kind = PANEL_ENVIRONMENT_HUMIDITY;
        break;
    case PACKET_SCD41_CO2:
        reading->kind = PANEL_ENVIRONMENT_CO2;
        break;
    case PACKET_TVOC_INDEX:
        reading->kind = PANEL_ENVIRONMENT_TVOC;
        break;
    default:
        return false;
    }

    const uint32_t bits = (uint32_t)decoded[1] |
                          ((uint32_t)decoded[2] << 8U) |
                          ((uint32_t)decoded[3] << 16U) |
                          ((uint32_t)decoded[4] << 24U);
    memcpy(&reading->value, &bits, sizeof(reading->value));
    return reading_in_range(reading->kind, reading->value);
}

void panel_environment_parser_reset(panel_environment_parser_t *parser)
{
    if (parser) memset(parser, 0, sizeof(*parser));
}

size_t panel_environment_parser_feed(
    panel_environment_parser_t *parser, const uint8_t *bytes, size_t length,
    panel_environment_reading_callback_t callback, void *context)
{
    if (!parser || (!bytes && length > 0)) return 0;
    size_t accepted = 0;
    for (size_t index = 0; index < length; ++index) {
        const uint8_t byte = bytes[index];
        if (byte == 0) {
            if (!parser->dropping && parser->length > 0) {
                panel_environment_reading_t reading;
                if (parse_frame(parser->encoded, parser->length, &reading)) {
                    if (callback) callback(&reading, context);
                    ++accepted;
                }
            }
            parser->length = 0;
            parser->dropping = false;
            continue;
        }
        if (parser->dropping) continue;
        if (parser->length >= sizeof(parser->encoded)) {
            parser->length = 0;
            parser->dropping = true;
            continue;
        }
        parser->encoded[parser->length++] = byte;
    }
    return accepted;
}
