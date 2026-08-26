#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* All addresses are in network byte order. */
bool panel_portal_source_allowed(uint32_t peer_ipv4,
                                 uint32_t ap_ipv4,
                                 uint32_t ap_netmask);
bool panel_portal_mapped_ipv4(const uint8_t ipv6[16], uint32_t *ipv4);

#ifdef __cplusplus
}
#endif
