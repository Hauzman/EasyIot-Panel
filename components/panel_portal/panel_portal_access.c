#include "panel_portal_access.h"

#include <string.h>

bool panel_portal_mapped_ipv4(const uint8_t ipv6[16], uint32_t *ipv4)
{
    if (!ipv6 || !ipv4) return false;
    static const uint8_t prefix[12] = {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff,
    };
    if (memcmp(ipv6, prefix, sizeof(prefix)) != 0) return false;
    memcpy(ipv4, ipv6 + sizeof(prefix), sizeof(*ipv4));
    return true;
}

bool panel_portal_source_allowed(uint32_t peer_ipv4,
                                 uint32_t ap_ipv4,
                                 uint32_t ap_netmask)
{
    if (!peer_ipv4 || !ap_ipv4 || !ap_netmask) return false;
    const uint32_t network = ap_ipv4 & ap_netmask;
    const uint32_t broadcast = network | ~ap_netmask;
    return (peer_ipv4 & ap_netmask) == network &&
           peer_ipv4 != network && peer_ipv4 != broadcast &&
           peer_ipv4 != ap_ipv4;
}
