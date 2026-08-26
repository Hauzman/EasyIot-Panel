#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Builds a minimal A-record response for a single, uncompressed IN/A query.
 * ap_ipv4_network_order must use the byte order returned by esp_netif. */
size_t panel_portal_dns_build_reply(const uint8_t *request,
                                    size_t request_length,
                                    uint8_t *reply,
                                    size_t reply_capacity,
                                    uint32_t ap_ipv4_network_order);

#ifdef __cplusplus
}
#endif
