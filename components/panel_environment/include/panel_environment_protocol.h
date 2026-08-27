#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PANEL_ENVIRONMENT_TEMPERATURE,
    PANEL_ENVIRONMENT_HUMIDITY,
    PANEL_ENVIRONMENT_CO2,
    PANEL_ENVIRONMENT_TVOC,
    PANEL_ENVIRONMENT_KIND_COUNT,
} panel_environment_kind_t;

typedef struct {
    uint64_t updated_ms[PANEL_ENVIRONMENT_KIND_COUNT];
    bool seen[PANEL_ENVIRONMENT_KIND_COUNT];
    bool stale[PANEL_ENVIRONMENT_KIND_COUNT];
} panel_environment_freshness_t;

typedef enum {
    PANEL_ENVIRONMENT_LINK_UNSEEN,
    PANEL_ENVIRONMENT_LINK_LIVE,
    PANEL_ENVIRONMENT_LINK_STALE,
} panel_environment_link_state_t;

typedef enum {
    PANEL_ENVIRONMENT_AVAILABILITY_NONE,
    PANEL_ENVIRONMENT_AVAILABILITY_LOCAL,
    PANEL_ENVIRONMENT_AVAILABILITY_PARTIAL,
    PANEL_ENVIRONMENT_AVAILABILITY_STALE,
} panel_environment_availability_t;

typedef struct {
    uint32_t observed_mask;
    uint32_t fresh_mask;
    uint32_t accepted_frame_count;
} panel_environment_health_t;

typedef struct {
    panel_environment_kind_t kind;
    float value;
} panel_environment_reading_t;

#define PANEL_ENVIRONMENT_ENCODED_FRAME_MAX 16

typedef struct {
    uint8_t encoded[PANEL_ENVIRONMENT_ENCODED_FRAME_MAX];
    size_t length;
    bool dropping;
} panel_environment_parser_t;

typedef void (*panel_environment_reading_callback_t)(
    const panel_environment_reading_t *reading, void *context);

void panel_environment_parser_reset(panel_environment_parser_t *parser);
size_t panel_environment_parser_feed(
    panel_environment_parser_t *parser, const uint8_t *bytes, size_t length,
    panel_environment_reading_callback_t callback, void *context);
bool panel_environment_format_value(panel_environment_kind_t kind, float value,
                                    char *text, size_t capacity);
void panel_environment_freshness_reset(
    panel_environment_freshness_t *freshness);
void panel_environment_freshness_note(
    panel_environment_freshness_t *freshness,
    panel_environment_kind_t kind, uint64_t now_ms);
uint32_t panel_environment_freshness_expire(
    panel_environment_freshness_t *freshness, uint64_t now_ms,
    uint64_t timeout_ms);
void panel_environment_health_reset(panel_environment_health_t *health);
void panel_environment_health_note(panel_environment_health_t *health,
                                   panel_environment_kind_t kind);
void panel_environment_health_expire(panel_environment_health_t *health,
                                     uint32_t expired_mask);
panel_environment_link_state_t panel_environment_health_state(
    const panel_environment_health_t *health);
uint8_t panel_environment_health_fresh_count(
    const panel_environment_health_t *health);
panel_environment_availability_t panel_environment_availability(
    const bool valid[PANEL_ENVIRONMENT_KIND_COUNT],
    const bool stale[PANEL_ENVIRONMENT_KIND_COUNT]);

#ifdef __cplusplus
}
#endif
