#include "panel_portal_dns.h"

#include <string.h>

enum {
    DNS_HEADER_SIZE = 12,
    DNS_ANSWER_SIZE = 16,
};

static uint16_t read_u16(const uint8_t *bytes)
{
    return (uint16_t)(((uint16_t)bytes[0] << 8) | bytes[1]);
}

static void write_u16(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)(value >> 8);
    bytes[1] = (uint8_t)value;
}

static void write_u32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)(value >> 24);
    bytes[1] = (uint8_t)(value >> 16);
    bytes[2] = (uint8_t)(value >> 8);
    bytes[3] = (uint8_t)value;
}

size_t panel_portal_dns_build_reply(const uint8_t *request,
                                    size_t request_length,
                                    uint8_t *reply,
                                    size_t reply_capacity,
                                    uint32_t ap_ipv4_network_order)
{
    if (!request || !reply || request_length < DNS_HEADER_SIZE ||
        request_length > reply_capacity ||
        reply_capacity - request_length < DNS_ANSWER_SIZE)
        return 0;

    const uint16_t flags = read_u16(request + 2);
    /* Accept only a normal, non-truncated query. RD is intentionally allowed. */
    if ((flags & 0xfa00U) != 0 || read_u16(request + 4) != 1 ||
        read_u16(request + 6) != 0 || read_u16(request + 8) != 0 ||
        read_u16(request + 10) != 0)
        return 0;

    size_t cursor = DNS_HEADER_SIZE;
    while (cursor < request_length && request[cursor] != 0) {
        const uint8_t label_length = request[cursor];
        if ((label_length & 0xc0U) != 0 || label_length > 63 ||
            cursor + 1U + label_length >= request_length)
            return 0;
        cursor += 1U + label_length;
    }
    if (cursor >= request_length) return 0;
    ++cursor;
    if (cursor + 4U != request_length || read_u16(request + cursor) != 1 ||
        read_u16(request + cursor + 2) != 1)
        return 0;

    memcpy(reply, request, request_length);
    write_u16(reply + 2, (uint16_t)(flags | 0x8400U));
    write_u16(reply + 6, 1);
    write_u16(reply + 8, 0);
    write_u16(reply + 10, 0);

    uint8_t *answer = reply + request_length;
    write_u16(answer, 0xc00cU);
    write_u16(answer + 2, 1);
    write_u16(answer + 4, 1);
    write_u32(answer + 6, 60);
    write_u16(answer + 10, 4);
    memcpy(answer + 12, &ap_ipv4_network_order, 4);
    return request_length + DNS_ANSWER_SIZE;
}
