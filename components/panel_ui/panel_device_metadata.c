#include "panel_device_metadata.h"

#include <stdio.h>

bool panel_device_host_is_ipv4(const char *host)
{
    if (!host || !host[0]) return false;
    const char *cursor = host;
    for (unsigned segment = 0; segment < 4; ++segment) {
        unsigned value = 0;
        unsigned digits = 0;
        while (*cursor >= '0' && *cursor <= '9') {
            value = value * 10U + (unsigned)(*cursor - '0');
            ++digits;
            if (digits > 3 || value > 255) return false;
            ++cursor;
        }
        if (digits == 0) return false;
        if (segment == 3) return *cursor == '\0';
        if (*cursor != '.') return false;
        ++cursor;
    }
    return false;
}

bool panel_device_metadata_format(const char *host, uint16_t port,
                                  const char *firmware,
                                  bool firmware_current,
                                  char *output, size_t capacity)
{
    if (!host || !host[0] || !port || !output || capacity == 0) return false;
    const char *kind = panel_device_host_is_ipv4(host) ? "IP" : "Hostname";
    char endpoint[96];
    const int endpoint_length =
        port == 80
            ? snprintf(endpoint, sizeof(endpoint), "%s %s", kind, host)
            : snprintf(endpoint, sizeof(endpoint), "%s %s:%u", kind, host,
                       (unsigned)port);
    if (endpoint_length < 0 || (size_t)endpoint_length >= sizeof(endpoint))
        return false;

    int length = 0;
    if (firmware && firmware[0]) {
        length = firmware_current
                     ? snprintf(output, capacity, "FW %s  |  %s", firmware,
                                endpoint)
                     : snprintf(output, capacity,
                                "FW %s last verified  |  %s", firmware,
                                endpoint);
    } else {
        length = snprintf(output, capacity, "FW unknown  |  %s", endpoint);
    }
    return length >= 0 && (size_t)length < capacity;
}
