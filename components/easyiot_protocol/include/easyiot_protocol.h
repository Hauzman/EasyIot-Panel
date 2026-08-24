#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define EASYIOT_CONFIG_MAX_BYTES 32768
#define EASYIOT_FEATURE_MAX 64
typedef enum { EASYIOT_PARSE_OK, EASYIOT_PARSE_INVALID_ARGUMENT,
    EASYIOT_PARSE_TOO_LARGE, EASYIOT_PARSE_TOO_DEEP,
    EASYIOT_PARSE_MALFORMED_JSON, EASYIOT_PARSE_INVALID_SCHEMA,
    EASYIOT_PARSE_FIELD_TOO_LONG, EASYIOT_PARSE_TOO_MANY_FEATURES,
    EASYIOT_PARSE_DUPLICATE_ID } easyiot_parse_result_t;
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
    char chip_id[32], node_id[32];
    size_t feature_count;
    easyiot_feature_t features[EASYIOT_FEATURE_MAX];
} easyiot_config_t;
easyiot_parse_result_t easyiot_parse_config(const char *, size_t,
                                            easyiot_config_t *);
const char *easyiot_parse_result_text(easyiot_parse_result_t);
#ifdef __cplusplus
}
#endif
