#include "panel_portal_form.h"

#include <stdint.h>
#include <string.h>

static int hex_value(char value)
{
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

static bool decode(const char *source, size_t length, char *output,
                   size_t capacity)
{
    if (!source || !output || capacity == 0) return false;
    size_t written = 0;
    for (size_t index = 0; index < length; ++index) {
        unsigned char value = (unsigned char)source[index];
        if (value == '+') {
            value = ' ';
        } else if (value == '%') {
            if (index + 2 >= length) return false;
            const int high = hex_value(source[index + 1]);
            const int low = hex_value(source[index + 2]);
            if (high < 0 || low < 0) return false;
            value = (unsigned char)((high << 4) | low);
            index += 2;
        }
        /* NUL/control bytes make form semantics ambiguous and are never valid
         * in an SSID or passphrase entered through this portal. */
        if (value < 0x20 || value == 0x7f || written + 1 >= capacity)
            return false;
        output[written++] = (char)value;
    }
    output[written] = '\0';
    return true;
}

void panel_portal_clear_credentials(panel_portal_credentials_t *credentials)
{
    if (!credentials) return;
    volatile unsigned char *bytes =
        (volatile unsigned char *)credentials;
    for (size_t index = 0; index < sizeof(*credentials); ++index)
        bytes[index] = 0;
}

bool panel_portal_parse_form(const char *body, size_t length,
                             panel_portal_credentials_t *credentials)
{
    if (!credentials) return false;
    panel_portal_clear_credentials(credentials);
    if (!body || length == 0 || length > PANEL_PORTAL_FORM_MAX)
        return false;

    bool has_ssid = false;
    bool has_password = false;
    size_t offset = 0;
    while (offset < length) {
        size_t end = offset;
        while (end < length && body[end] != '&') ++end;
        size_t equal = offset;
        while (equal < end && body[equal] != '=') ++equal;
        if (equal == end) goto invalid;

        const size_t key_length = equal - offset;
        const char *value = body + equal + 1;
        const size_t value_length = end - equal - 1;
        if (key_length == 4 && memcmp(body + offset, "ssid", 4) == 0) {
            if (has_ssid ||
                !decode(value, value_length, credentials->ssid,
                        sizeof(credentials->ssid)))
                goto invalid;
            has_ssid = true;
        } else if (key_length == 8 &&
                   memcmp(body + offset, "password", 8) == 0) {
            if (has_password ||
                !decode(value, value_length, credentials->password,
                        sizeof(credentials->password)))
                goto invalid;
            has_password = true;
        }
        offset = end + 1;
    }

    if (!has_ssid || credentials->ssid[0] == '\0') goto invalid;
    /* Missing password and an explicitly empty password both mean an open AP. */
    return true;

invalid:
    panel_portal_clear_credentials(credentials);
    return false;
}
