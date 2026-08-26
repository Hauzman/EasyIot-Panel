#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

bool panel_portal_html_escape(const char *input, char *output,
                              size_t output_size);
bool panel_portal_html_show_networks(const char *query);

#ifdef __cplusplus
}
#endif
