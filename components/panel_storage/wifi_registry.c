#include "wifi_registry.h"

#include <string.h>

static bool terminated_within(const char *text, size_t capacity)
{
    return text && memchr(text, '\0', capacity) != NULL;
}

static void secure_zero(void *memory, size_t length)
{
    volatile unsigned char *bytes = memory;
    while (length-- > 0) *bytes++ = 0;
}

bool panel_wifi_credentials_valid(const panel_wifi_credentials_t *credentials)
{
    return credentials &&
           terminated_within(credentials->ssid, sizeof(credentials->ssid)) &&
           credentials->ssid[0] != '\0' &&
           terminated_within(credentials->password,
                             sizeof(credentials->password));
}

bool panel_wifi_registry_valid(const panel_wifi_registry_t *registry)
{
    if (!registry || registry->count > PANEL_WIFI_CREDENTIAL_MAX) return false;
    for (uint8_t index = 0; index < registry->count; ++index) {
        if (!panel_wifi_credentials_valid(&registry->networks[index]))
            return false;
        for (uint8_t previous = 0; previous < index; ++previous) {
            if (strcmp(registry->networks[previous].ssid,
                       registry->networks[index].ssid) == 0)
                return false;
        }
    }
    return true;
}

bool panel_wifi_registry_upsert(const panel_wifi_registry_t *current,
                                const panel_wifi_credentials_t *credentials,
                                panel_wifi_registry_t *updated)
{
    if (!panel_wifi_registry_valid(current) ||
        !panel_wifi_credentials_valid(credentials) || !updated)
        return false;

    panel_wifi_registry_t result = {0};
    result.networks[0] = *credentials;
    result.count = 1;
    for (uint8_t index = 0;
         index < current->count && result.count < PANEL_WIFI_CREDENTIAL_MAX;
         ++index) {
        if (strcmp(current->networks[index].ssid, credentials->ssid) == 0)
            continue;
        result.networks[result.count++] = current->networks[index];
    }
    *updated = result;
    secure_zero(&result, sizeof(result));
    return true;
}

bool panel_wifi_registry_remove(const panel_wifi_registry_t *current,
                                const char *ssid,
                                panel_wifi_registry_t *updated,
                                bool *removed)
{
    if (!panel_wifi_registry_valid(current) || !ssid || !ssid[0] ||
        !updated || !removed)
        return false;

    panel_wifi_registry_t result = {0};
    *removed = false;
    for (uint8_t index = 0; index < current->count; ++index) {
        if (strcmp(current->networks[index].ssid, ssid) == 0) {
            *removed = true;
            continue;
        }
        result.networks[result.count++] = current->networks[index];
    }
    *updated = result;
    secure_zero(&result, sizeof(result));
    return true;
}

int panel_wifi_registry_select_visible(
    const panel_wifi_registry_t *registry,
    const char *const visible_ssids[], const int8_t visible_rssi[],
    size_t visible_count, const char *rejected_ssid)
{
    if (!panel_wifi_registry_valid(registry) ||
        (visible_count > 0 && (!visible_ssids || !visible_rssi)))
        return -1;

    int selected = -1;
    int selected_rssi = -129;
    // Saved-network order breaks equal-signal ties, so selection remains
    // deterministic and prefers the most recently added credential.
    for (uint8_t saved = 0; saved < registry->count; ++saved) {
        if (rejected_ssid && rejected_ssid[0] &&
            strcmp(registry->networks[saved].ssid, rejected_ssid) == 0)
            continue;
        for (size_t visible = 0; visible < visible_count; ++visible) {
            if (!visible_ssids[visible] ||
                strcmp(registry->networks[saved].ssid,
                       visible_ssids[visible]) != 0)
                continue;
            if (visible_rssi[visible] > selected_rssi) {
                selected = saved;
                selected_rssi = visible_rssi[visible];
            }
        }
    }
    return selected;
}
