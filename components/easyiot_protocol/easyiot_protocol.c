#include "easyiot_protocol.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

easyiot_parse_result_t easyiot_json_check_nesting(const char *p, size_t length)
{
    unsigned depth = 0; bool string = false, escaped = false;
    for (size_t i = 0; i < length; ++i) {
        char c = p[i];
        if (string) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') string = false;
        } else if (c == '"') string = true;
        else if (c == '{' || c == '[') {
            if (++depth > 16) return EASYIOT_PARSE_TOO_DEEP;
        } else if (c == '}' || c == ']') {
            if (depth == 0) return EASYIOT_PARSE_MALFORMED_JSON;
            --depth;
        }
    }
    return string || depth ? EASYIOT_PARSE_MALFORMED_JSON : EASYIOT_PARSE_OK;
}

easyiot_config_payload_kind_t easyiot_config_payload_kind(const char *payload,
                                                          size_t length)
{
    if (!payload || !length) return EASYIOT_CONFIG_PAYLOAD_EMPTY;
    size_t index = 0;
    while (index < length && isspace((unsigned char)payload[index])) ++index;
    if (index == length) return EASYIOT_CONFIG_PAYLOAD_EMPTY;
    return payload[index] == '{' ? EASYIOT_CONFIG_PAYLOAD_JSON_OBJECT
                                 : EASYIOT_CONFIG_PAYLOAD_OTHER;
}

easyiot_config_normalize_result_t easyiot_config_normalize(char *payload,
                                                           size_t *length)
{
    if (!payload || !length || !*length)
        return EASYIOT_CONFIG_NORMALIZE_REJECTED_NUL;

    bool string = false;
    bool escaped = false;
    size_t nul_offset = *length;
    for (size_t index = 0; index < *length; ++index) {
        const char byte = payload[index];
        if (byte == '\0') {
            if (string || nul_offset != *length)
                return EASYIOT_CONFIG_NORMALIZE_REJECTED_NUL;
            nul_offset = index;
            continue;
        }
        if (string) {
            if (escaped)
                escaped = false;
            else if (byte == '\\')
                escaped = true;
            else if (byte == '"')
                string = false;
        } else if (byte == '"') {
            string = true;
        }
    }
    if (nul_offset == *length) return EASYIOT_CONFIG_NORMALIZE_UNCHANGED;

    memmove(payload + nul_offset, payload + nul_offset + 1,
            *length - nul_offset - 1);
    --*length;
    payload[*length] = '\0';
    return EASYIOT_CONFIG_NORMALIZE_REMOVED_SEPARATOR_NUL;
}

static easyiot_parse_result_t required_string(const cJSON *object,
                                               const char *key, char *out,
                                               size_t capacity)
{
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(object, key);
    if (!cJSON_IsString(value) || !value->valuestring || !value->valuestring[0])
        return EASYIOT_PARSE_INVALID_SCHEMA;
    size_t length = strlen(value->valuestring);
    if (length >= capacity) return EASYIOT_PARSE_FIELD_TOO_LONG;
    memcpy(out, value->valuestring, length + 1);
    return EASYIOT_PARSE_OK;
}

static bool binary_family(const char *family)
{
    // Current EasyIot firmware serializes light actuators as "LIGHT". Keep
    // accepting the historical misspelling for compatibility with older test
    // and development firmware already deployed on local boards.
    return !strcmp(family, "SWITCH") || !strcmp(family, "LIGHT") ||
           !strcmp(family, "LIGTH") || !strcmp(family, "GARDEN");
}

bool easyiot_parse_climate_state(const char *payload, size_t length,
                                 easyiot_climate_reading_t *reading)
{
    if (!payload || !reading || length == 0 || length > EASYIOT_SSE_DATA_MAX)
        return false;
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(payload, length, &end, 0);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    while (end < payload + length && isspace((unsigned char)*end)) ++end;
    if (end != payload + length) {
        cJSON_Delete(root);
        return false;
    }

    easyiot_climate_reading_t parsed = {0};
    const cJSON *temperature =
        cJSON_GetObjectItemCaseSensitive(root, "temperature");
    const cJSON *humidity =
        cJSON_GetObjectItemCaseSensitive(root, "humidity");
    if (temperature) {
        if (!cJSON_IsNumber(temperature) ||
            !isfinite(temperature->valuedouble) ||
            temperature->valuedouble < -40.0 ||
            temperature->valuedouble > 125.0) {
            cJSON_Delete(root);
            return false;
        }
        parsed.has_temperature = true;
        parsed.temperature = (float)temperature->valuedouble;
    }
    if (humidity) {
        if (!cJSON_IsNumber(humidity) || !isfinite(humidity->valuedouble) ||
            humidity->valuedouble < 0.0 || humidity->valuedouble > 100.0) {
            cJSON_Delete(root);
            return false;
        }
        parsed.has_humidity = true;
        parsed.humidity = (float)humidity->valuedouble;
    }
    cJSON_Delete(root);
    if (!parsed.has_temperature && !parsed.has_humidity) return false;
    *reading = parsed;
    return true;
}

easyiot_parse_result_t easyiot_parse_config(const char *payload, size_t length,
                                            easyiot_config_t *output)
{
    if (!payload || !output || !length) return EASYIOT_PARSE_INVALID_ARGUMENT;
    if (length > EASYIOT_CONFIG_MAX_BYTES) return EASYIOT_PARSE_TOO_LARGE;

    /* Parsing remains strict. Transport compatibility normalization, when
     * required for a deployed board, happens explicitly before this API. */
    if (memchr(payload, '\0', length)) {
        return EASYIOT_PARSE_MALFORMED_JSON;
    }
    easyiot_parse_result_t result = easyiot_json_check_nesting(payload, length);
    if (result != EASYIOT_PARSE_OK) return result;
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(payload, length, &end, 0);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root); return EASYIOT_PARSE_MALFORMED_JSON;
    }
    while (end < payload + length && isspace((unsigned char)*end)) ++end;
    if (end != payload + length) result = EASYIOT_PARSE_MALFORMED_JSON;
    // The bounded 64-feature model is intentionally large. Keeping it off the
    // caller's task stack prevents a valid device response from overflowing a
    // small embedded worker stack.
    easyiot_config_t *parsed = calloc(1, sizeof(*parsed));
    if (!parsed) {
        cJSON_Delete(root);
        return EASYIOT_PARSE_OUT_OF_MEMORY;
    }
    if (result == EASYIOT_PARSE_OK)
        result = required_string(root, "chipId", parsed->chip_id,
                                 sizeof(parsed->chip_id));
    if (result == EASYIOT_PARSE_OK)
        result = required_string(root, "nodeId", parsed->node_id,
                                 sizeof(parsed->node_id));
    // Older boards omit these fields. Missing or oversized metadata disables
    // release lookup without affecting the board's controls.
    (void)required_string(root, "firmware", parsed->firmware.installed,
                          sizeof(parsed->firmware.installed));
    (void)required_string(root, "mcu", parsed->firmware.variant,
                          sizeof(parsed->firmware.variant));
    const cJSON *features = cJSON_GetObjectItemCaseSensitive(root, "features");
    if (result == EASYIOT_PARSE_OK && !cJSON_IsArray(features))
        result = EASYIOT_PARSE_INVALID_SCHEMA;
    int count = cJSON_IsArray(features) ? cJSON_GetArraySize(features) : 0;
    if (result == EASYIOT_PARSE_OK && count > EASYIOT_FEATURE_MAX)
        result = EASYIOT_PARSE_TOO_MANY_FEATURES;
    for (int i = 0; result == EASYIOT_PARSE_OK && i < count; ++i) {
        const cJSON *item = cJSON_GetArrayItem(features, i);
        easyiot_feature_t *f = &parsed->features[i];
        if (!cJSON_IsObject(item)) { result = EASYIOT_PARSE_INVALID_SCHEMA; break; }
        result = required_string(item, "id", f->id, sizeof(f->id));
        if (result == EASYIOT_PARSE_OK) result = required_string(item, "name", f->name, sizeof(f->name));
        if (result == EASYIOT_PARSE_OK) result = required_string(item, "family", f->family, sizeof(f->family));
        if (result == EASYIOT_PARSE_OK) result = required_string(item, "driver", f->driver, sizeof(f->driver));
        for (int j = 0; result == EASYIOT_PARSE_OK && j < i; ++j)
            if (!strcmp(parsed->features[j].id, f->id)) result = EASYIOT_PARSE_DUPLICATE_ID;
        const cJSON *group = cJSON_GetObjectItemCaseSensitive(item, "group");
        if (result == EASYIOT_PARSE_OK && !cJSON_IsString(group)) result = EASYIOT_PARSE_INVALID_SCHEMA;
        if (result != EASYIOT_PARSE_OK) break;
        if (!strcmp(group->valuestring, "ACTUATOR")) f->kind = EASYIOT_FEATURE_ACTUATOR;
        else if (!strcmp(group->valuestring, "SENSOR")) f->kind = EASYIOT_FEATURE_SENSOR;
        const cJSON *state = cJSON_GetObjectItemCaseSensitive(item, "state");
        if (cJSON_IsNumber(state) && state->valuedouble >= INT32_MIN &&
            state->valuedouble <= INT32_MAX && state->valuedouble == state->valueint) {
            f->state_kind = EASYIOT_STATE_NUMBER; f->numeric_state = state->valueint;
        } else if (cJSON_IsString(state) && state->valuestring) {
            size_t n = strlen(state->valuestring);
            if (n >= sizeof(f->text_state)) result = EASYIOT_PARSE_FIELD_TOO_LONG;
            else { memcpy(f->text_state, state->valuestring, n + 1); f->state_kind = EASYIOT_STATE_TEXT; }
        } else if (state && !cJSON_IsNull(state)) result = EASYIOT_PARSE_INVALID_SCHEMA;
        f->milestone_binary_control = f->kind == EASYIOT_FEATURE_ACTUATOR &&
            f->state_kind == EASYIOT_STATE_NUMBER && binary_family(f->family) &&
            (f->numeric_state == 0 || f->numeric_state == 100);
    }
    if (result == EASYIOT_PARSE_OK) {
        parsed->feature_count = count;
        *output = *parsed;
    }
    free(parsed);
    cJSON_Delete(root);
    return result;
}

const char *easyiot_parse_result_text(easyiot_parse_result_t result)
{
    static const char *const texts[] = {"ok", "invalid argument", "payload too large",
        "JSON too deep", "malformed JSON", "invalid schema", "field too long",
        "too many features", "duplicate feature id", "out of memory"};
    return result <= EASYIOT_PARSE_OUT_OF_MEMORY ? texts[result] : "unknown";
}
