#include "easyiot_protocol.h"

#include <string.h>

static void clear_pending_event(easyiot_sse_parser_t *parser)
{
    parser->event_name[0] = '\0';
    parser->data[0] = '\0';
    parser->data_length = 0;
    parser->has_data = false;
}

void easyiot_sse_parser_init(easyiot_sse_parser_t *parser)
{
    if (parser) memset(parser, 0, sizeof(*parser));
}

static easyiot_sse_result_t copy_field(char *output, size_t capacity,
                                       const char *value, size_t length)
{
    if (length >= capacity) return EASYIOT_SSE_EVENT_TOO_LARGE;
    if (length) memcpy(output, value, length);
    output[length] = '\0';
    return EASYIOT_SSE_OK;
}

static easyiot_sse_result_t append_data(easyiot_sse_parser_t *parser,
                                        const char *value, size_t length)
{
    const size_t separator = parser->has_data ? 1 : 0;
    if (parser->data_length > EASYIOT_SSE_DATA_MAX ||
        separator + length > EASYIOT_SSE_DATA_MAX - parser->data_length)
        return EASYIOT_SSE_EVENT_TOO_LARGE;
    if (separator) parser->data[parser->data_length++] = '\n';
    if (length) {
        memcpy(parser->data + parser->data_length, value, length);
        parser->data_length += length;
    }
    parser->data[parser->data_length] = '\0';
    parser->has_data = true;
    return EASYIOT_SSE_OK;
}

static easyiot_sse_result_t process_line(
    easyiot_sse_parser_t *parser, size_t length,
    easyiot_sse_event_callback_t callback, void *context)
{
    if (length && parser->line[length - 1] == '\r') --length;
    if (!length) {
        if (parser->has_data) {
            easyiot_sse_event_t event = {0};
            const char *name = parser->event_name[0]
                                   ? parser->event_name
                                   : "message";
            memcpy(event.event, name, strlen(name) + 1);
            memcpy(event.data, parser->data, parser->data_length + 1);
            memcpy(event.id, parser->last_event_id,
                   strlen(parser->last_event_id) + 1);
            callback(&event, context);
        }
        clear_pending_event(parser);
        return EASYIOT_SSE_OK;
    }
    if (parser->line[0] == ':') return EASYIOT_SSE_OK;

    size_t colon = 0;
    while (colon < length && parser->line[colon] != ':') ++colon;
    size_t value_offset = colon < length ? colon + 1 : length;
    if (value_offset < length && parser->line[value_offset] == ' ')
        ++value_offset;
    const char *value = parser->line + value_offset;
    const size_t value_length = length - value_offset;

    if (colon == 5 && memcmp(parser->line, "event", 5) == 0)
        return copy_field(parser->event_name, sizeof(parser->event_name),
                          value, value_length);
    if (colon == 4 && memcmp(parser->line, "data", 4) == 0)
        return append_data(parser, value, value_length);
    if (colon == 2 && memcmp(parser->line, "id", 2) == 0) {
        for (size_t index = 0; index < value_length; ++index)
            if (value[index] == '\0') return EASYIOT_SSE_OK;
        return copy_field(parser->last_event_id,
                          sizeof(parser->last_event_id), value, value_length);
    }
    return EASYIOT_SSE_OK;
}

easyiot_sse_result_t easyiot_sse_feed(easyiot_sse_parser_t *parser,
                                      const char *bytes, size_t length,
                                      easyiot_sse_event_callback_t callback,
                                      void *context)
{
    if (!parser || (!bytes && length) || !callback)
        return EASYIOT_SSE_INVALID_ARGUMENT;
    for (size_t index = 0; index < length; ++index) {
        const char byte = bytes[index];
        if (byte == '\0') {
            easyiot_sse_parser_init(parser);
            return EASYIOT_SSE_INVALID_ENCODING;
        }
        if (byte == '\n') {
            const easyiot_sse_result_t result = process_line(
                parser, parser->line_length, callback, context);
            parser->line_length = 0;
            parser->line[0] = '\0';
            if (result != EASYIOT_SSE_OK) {
                easyiot_sse_parser_init(parser);
                return result;
            }
            continue;
        }
        if (parser->line_length >= EASYIOT_SSE_LINE_MAX) {
            easyiot_sse_parser_init(parser);
            return EASYIOT_SSE_LINE_TOO_LONG;
        }
        parser->line[parser->line_length++] = byte;
        parser->line[parser->line_length] = '\0';
    }
    return EASYIOT_SSE_OK;
}

const char *easyiot_sse_result_text(easyiot_sse_result_t result)
{
    static const char *const texts[] = {
        "ok", "invalid argument", "line too long", "event too large",
        "invalid encoding",
    };
    return result <= EASYIOT_SSE_INVALID_ENCODING ? texts[result] : "unknown";
}
