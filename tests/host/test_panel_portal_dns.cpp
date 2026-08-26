#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "panel_portal_dns.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static std::array<uint8_t, 29> valid_query()
{
    return {0x12, 0x34, 0x01, 0x00, 0x00, 0x01, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x05, 's',  'e',  't',
            'u',  'p',  0x05, 'l',  'o',  'c',  'a',  'l',
            0x00, 0x00, 0x01, 0x00, 0x01};
}

int main()
{
    auto query = valid_query();
    std::array<uint8_t, 64> reply{};
    const uint32_t address = 0x0104a8c0U; /* 192.168.4.1 in network memory order. */
    const size_t length = panel_portal_dns_build_reply(
        query.data(), query.size(), reply.data(), reply.size(), address);
    require(length == query.size() + 16, "valid IN/A query must be answered");
    require(reply[0] == 0x12 && reply[1] == 0x34,
            "transaction ID must be preserved");
    require(reply[2] == 0x85 && reply[3] == 0x00,
            "reply and authoritative flags must be set while preserving RD");
    require(reply[6] == 0 && reply[7] == 1,
            "reply must contain one answer");
    require(reply[length - 4] == 0xc0 && reply[length - 3] == 0xa8 &&
                reply[length - 2] == 0x04 && reply[length - 1] == 0x01,
            "reply must contain the AP address");

    require(panel_portal_dns_build_reply(query.data(), 11, reply.data(),
                                         reply.size(), address) == 0,
            "truncated header must fail");
    auto response = query;
    response[2] |= 0x80;
    require(panel_portal_dns_build_reply(response.data(), response.size(),
                                         reply.data(), reply.size(), address) == 0,
            "a DNS response must not be answered");
    auto compressed = query;
    compressed[12] = 0xc0;
    require(panel_portal_dns_build_reply(compressed.data(), compressed.size(),
                                         reply.data(), reply.size(), address) == 0,
            "compressed question names must fail closed");
    auto aaaa = query;
    aaaa[27] = 0x1c;
    require(panel_portal_dns_build_reply(aaaa.data(), aaaa.size(), reply.data(),
                                         reply.size(), address) == 0,
            "unsupported AAAA queries must be ignored");
    auto extra = query;
    extra[11] = 1;
    require(panel_portal_dns_build_reply(extra.data(), extra.size(), reply.data(),
                                         reply.size(), address) == 0,
            "queries claiming additional records must fail closed");
    require(panel_portal_dns_build_reply(query.data(), query.size(), reply.data(),
                                         query.size() + 15, address) == 0,
            "insufficient reply capacity must fail");
    return 0;
}
