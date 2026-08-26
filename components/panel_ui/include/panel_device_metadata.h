#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

bool panel_device_host_is_ipv4(const char *host);
bool panel_device_metadata_format(const char *host, uint16_t port,
                                  const char *firmware,
                                  bool firmware_current,
                                  char *output, size_t capacity);

#ifdef __cplusplus
}
#endif
