#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>

#include "panel_portal_access.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

int main()
{
    const uint32_t ap = inet_addr("192.168.4.1");
    const uint32_t mask = inet_addr("255.255.255.0");
    require(panel_portal_source_allowed(inet_addr("192.168.4.2"), ap, mask),
            "a SoftAP DHCP client must be allowed");
    require(panel_portal_source_allowed(inet_addr("192.168.4.254"), ap, mask),
            "the upper valid SoftAP host must be allowed");
    require(!panel_portal_source_allowed(inet_addr("192.168.2.25"), ap, mask),
            "a station-LAN client must be rejected");
    require(!panel_portal_source_allowed(inet_addr("192.168.4.0"), ap, mask),
            "the network address must be rejected");
    require(!panel_portal_source_allowed(inet_addr("192.168.4.255"), ap, mask),
            "the broadcast address must be rejected");
    require(!panel_portal_source_allowed(ap, ap, mask),
            "the AP address itself must be rejected as a peer");
    require(!panel_portal_source_allowed(0, ap, mask),
            "an unspecified peer must be rejected");
    require(!panel_portal_source_allowed(inet_addr("192.168.4.2"), ap, 0),
            "a missing netmask must fail closed");

    const uint8_t mapped[16] = {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff,
        192, 168, 4, 2,
    };
    uint32_t extracted = 0;
    require(panel_portal_mapped_ipv4(mapped, &extracted),
            "an IPv4-mapped IPv6 address must decode");
    require(extracted == inet_addr("192.168.4.2"),
            "mapped address bytes must retain network order");
    uint8_t native_ipv6[16] = {0x20, 0x01, 0x0d, 0xb8};
    require(!panel_portal_mapped_ipv4(native_ipv6, &extracted),
            "a native IPv6 address must fail closed");
    return 0;
}
