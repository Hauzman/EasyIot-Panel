#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define EASYIOT_CONFIG_MAX_BYTES 32768
#define EASYIOT_FEATURE_MAX 64
#define EASYIOT_SSE_LINE_MAX 128
#define EASYIOT_SSE_EVENT_NAME_MAX 23
#define EASYIOT_SSE_DATA_MAX 95
#define EASYIOT_SSE_ID_MAX 31
typedef enum { EASYIOT_PARSE_OK, EASYIOT_PARSE_INVALID_ARGUMENT,
    EASYIOT_PARSE_TOO_LARGE, EASYIOT_PARSE_TOO_DEEP,
    EASYIOT_PARSE_MALFORMED_JSON, EASYIOT_PARSE_INVALID_SCHEMA,
    EASYIOT_PARSE_FIELD_TOO_LONG, EASYIOT_PARSE_TOO_MANY_FEATURES,
    EASYIOT_PARSE_DUPLICATE_ID, EASYIOT_PARSE_OUT_OF_MEMORY } easyiot_parse_result_t;
typedef enum {
    EASYIOT_CONFIG_PAYLOAD_EMPTY,
    EASYIOT_CONFIG_PAYLOAD_JSON_OBJECT,
    EASYIOT_CONFIG_PAYLOAD_OTHER,
} easyiot_config_payload_kind_t;
typedef enum {
    EASYIOT_CONFIG_NORMALIZE_UNCHANGED,
    EASYIOT_CONFIG_NORMALIZE_REMOVED_SEPARATOR_NUL,
    EASYIOT_CONFIG_NORMALIZE_REJECTED_NUL,
} easyiot_config_normalize_result_t;
typedef enum { EASYIOT_FEATURE_UNKNOWN, EASYIOT_FEATURE_ACTUATOR,
    EASYIOT_FEATURE_SENSOR } easyiot_feature_kind_t;
typedef enum { EASYIOT_STATE_NONE, EASYIOT_STATE_NUMBER,
    EASYIOT_STATE_TEXT } easyiot_state_kind_t;
typedef struct {
    char id[24], name[24], family[32], driver[32], text_state[32];
    easyiot_feature_kind_t kind;
    easyiot_state_kind_t state_kind;
    int32_t numeric_state;
    bool milestone_binary_control;
} easyiot_feature_t;
typedef struct {
    bool has_temperature;
    bool has_humidity;
    float temperature;
    float humidity;
} easyiot_climate_reading_t;
typedef struct {
    char installed[24], variant[24];
} easyiot_board_firmware_t;
typedef struct {
    easyiot_board_firmware_t firmware;
    char chip_id[32], node_id[32];
    size_t feature_count;
    easyiot_feature_t features[EASYIOT_FEATURE_MAX];
} easyiot_config_t;

typedef enum {
    EASYIOT_SSE_OK,
    EASYIOT_SSE_INVALID_ARGUMENT,
    EASYIOT_SSE_LINE_TOO_LONG,
    EASYIOT_SSE_EVENT_TOO_LARGE,
    EASYIOT_SSE_INVALID_ENCODING,
} easyiot_sse_result_t;

typedef struct {
    char event[EASYIOT_SSE_EVENT_NAME_MAX + 1];
    char data[EASYIOT_SSE_DATA_MAX + 1];
    char id[EASYIOT_SSE_ID_MAX + 1];
} easyiot_sse_event_t;

typedef void (*easyiot_sse_event_callback_t)(const easyiot_sse_event_t *event,
                                              void *context);

typedef struct {
    char line[EASYIOT_SSE_LINE_MAX + 1];
    size_t line_length;
    char event_name[EASYIOT_SSE_EVENT_NAME_MAX + 1];
    char data[EASYIOT_SSE_DATA_MAX + 1];
    size_t data_length;
    char last_event_id[EASYIOT_SSE_ID_MAX + 1];
    bool has_data;
} easyiot_sse_parser_t;

easyiot_parse_result_t easyiot_json_check_nesting(const char *, size_t);
easyiot_parse_result_t easyiot_parse_config(const char *, size_t,
                                            easyiot_config_t *);
bool easyiot_feature_is_climate_sensor(const easyiot_feature_t *feature);
bool easyiot_parse_climate_state(const char *payload, size_t length,
                                 easyiot_climate_reading_t *reading);
easyiot_config_payload_kind_t easyiot_config_payload_kind(const char *, size_t);
easyiot_config_normalize_result_t easyiot_config_normalize(char *payload,
                                                           size_t *length);
const char *easyiot_parse_result_text(easyiot_parse_result_t);
void easyiot_sse_parser_init(easyiot_sse_parser_t *parser);
easyiot_sse_result_t easyiot_sse_feed(easyiot_sse_parser_t *parser,
                                      const char *bytes, size_t length,
                                      easyiot_sse_event_callback_t callback,
                                      void *context);
const char *easyiot_sse_result_text(easyiot_sse_result_t result);
#ifdef __cplusplus
}
#endif
