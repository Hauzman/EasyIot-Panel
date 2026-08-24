#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "easyiot_protocol.h"

struct Captured {
    std::string event;
    std::string data;
    std::string id;
};

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static void capture(const easyiot_sse_event_t *event, void *context)
{
    auto *events = static_cast<std::vector<Captured> *>(context);
    events->push_back({event->event, event->data, event->id});
}

static easyiot_sse_result_t feed_chunks(easyiot_sse_parser_t *parser,
                                        const std::string &input,
                                        size_t chunk_size,
                                        std::vector<Captured> *events)
{
    for (size_t offset = 0; offset < input.size(); offset += chunk_size) {
        const size_t count =
            std::min(chunk_size, input.size() - offset);
        const easyiot_sse_result_t result = easyiot_sse_feed(
            parser, input.data() + offset, count, capture, events);
        if (result != EASYIOT_SSE_OK) return result;
    }
    return EASYIOT_SSE_OK;
}

int main()
{
    for (size_t chunk = 1; chunk <= 11; ++chunk) {
        easyiot_sse_parser_t parser{};
        easyiot_sse_parser_init(&parser);
        std::vector<Captured> events;
        const std::string input =
            ": heartbeat\r\nevent: stable-switch-id\r\n"
            "id: 12345\r\ndata: 100\r\n\r\n";
        require(feed_chunks(&parser, input, chunk, &events) == EASYIOT_SSE_OK,
                "valid CRLF stream must parse across arbitrary chunks");
        require(events.size() == 1, "one event must dispatch");
        require(events[0].event == "stable-switch-id",
                "named stable ID event must be preserved");
        require(events[0].data == "100", "event data must be preserved");
        require(events[0].id == "12345", "event ID must be preserved");
    }

    easyiot_sse_parser_t parser{};
    easyiot_sse_parser_init(&parser);
    std::vector<Captured> events;
    const char multiline[] = "data:first\ndata: second\n\ndata: 0\n\n";
    require(easyiot_sse_feed(&parser, multiline, sizeof(multiline) - 1,
                             capture, &events) == EASYIOT_SSE_OK,
            "LF and multiline data must parse");
    require(events.size() == 2, "two LF events must dispatch");
    require(events[0].event == "message", "unnamed event defaults to message");
    require(events[0].data == "first\nsecond",
            "multiline data must join with newline");
    require(events[1].id.empty(), "empty initial event ID remains empty");

    easyiot_sse_parser_init(&parser);
    events.clear();
    const char persistent_id[] =
        "id: 77\nevent: a\ndata: 0\n\nevent: b\ndata: 100\n\n";
    require(easyiot_sse_feed(&parser, persistent_id,
                             sizeof(persistent_id) - 1, capture,
                             &events) == EASYIOT_SSE_OK,
            "persistent event ID stream must parse");
    require(events.size() == 2 && events[0].id == "77" &&
                events[1].id == "77",
            "last event ID must persist across dispatches");

    easyiot_sse_parser_init(&parser);
    events.clear();
    std::string oversized_line(EASYIOT_SSE_LINE_MAX + 1, 'x');
    require(easyiot_sse_feed(&parser, oversized_line.data(),
                             oversized_line.size(), capture, &events) ==
                EASYIOT_SSE_LINE_TOO_LONG,
            "oversized line must fail closed");
    require(events.empty(), "oversized input must not dispatch partial data");

    easyiot_sse_parser_init(&parser);
    events.clear();
    const std::string oversized_data =
        "data: " + std::string(EASYIOT_SSE_DATA_MAX, 'x') +
        "\ndata: y\n\n";
    require(easyiot_sse_feed(&parser, oversized_data.data(),
                             oversized_data.size(), capture, &events) ==
                EASYIOT_SSE_EVENT_TOO_LARGE,
            "oversized multiline event must fail closed");
    require(events.empty(), "oversized event must not dispatch");

    easyiot_sse_parser_init(&parser);
    events.clear();
    const char invalid[] = {'d', 'a', 't', 'a', ':', ' ', '\0', '\n', '\n'};
    require(easyiot_sse_feed(&parser, invalid, sizeof(invalid), capture,
                             &events) == EASYIOT_SSE_INVALID_ENCODING,
            "embedded NUL must be rejected");
    return 0;
}
