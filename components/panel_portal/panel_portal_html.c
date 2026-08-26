#include "panel_portal_html.h"

#include <string.h>

bool panel_portal_html_escape(const char *input, char *output,
                              size_t output_size)
{
    if (!input || !output || output_size == 0) return false;
    size_t used = 0;
    while (*input) {
        const char *replacement = NULL;
        switch (*input) {
        case '&': replacement = "&amp;"; break;
        case '<': replacement = "&lt;"; break;
        case '>': replacement = "&gt;"; break;
        case '"': replacement = "&quot;"; break;
        case '\'': replacement = "&#39;"; break;
        default: break;
        }
        const size_t length = replacement ? strlen(replacement) : 1;
        if (used + length >= output_size) {
            output[0] = '\0';
            return false;
        }
        if (replacement) {
            memcpy(output + used, replacement, length);
        } else {
            output[used] = *input;
        }
        used += length;
        ++input;
    }
    output[used] = '\0';
    return true;
}

bool panel_portal_html_show_networks(const char *query)
{
    return query && strcmp(query, "scan=1") == 0;
}
