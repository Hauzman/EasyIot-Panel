#include "device_registry_migration.h"

#include <string.h>

static bool bounded(const char *value, size_t capacity, bool allow_empty)
{
    const size_t length = strnlen(value, capacity);
    return length < capacity && (allow_empty || length > 0);
}

static bool legacy_device_valid(const panel_device_credentials_v2_t *device)
{
    return device &&
           bounded(device->hardware_id, sizeof(device->hardware_id), false) &&
           bounded(device->display_name, sizeof(device->display_name), true) &&
           bounded(device->host, sizeof(device->host), true) &&
           (device->host[0] == '\0' || device->port != 0) &&
           bounded(device->username, sizeof(device->username), true) &&
           bounded(device->password, sizeof(device->password), true) &&
           (device->password[0] == '\0' || device->username[0] != '\0');
}

bool panel_device_registry_migrate_v2(
    const panel_device_registry_v2_t *legacy,
    panel_device_registry_t *current)
{
    if (!current) return false;
    memset(current, 0, sizeof(*current));
    if (!legacy || legacy->count > PANEL_DEVICE_CREDENTIAL_MAX) return false;
    current->count = legacy->count;
    for (size_t index = 0; index < legacy->count; ++index) {
        const panel_device_credentials_v2_t *source =
            &legacy->devices[index];
        if (!legacy_device_valid(source)) {
            memset(current, 0, sizeof(*current));
            return false;
        }
        for (size_t earlier = 0; earlier < index; ++earlier)
            if (strcmp(source->hardware_id,
                       legacy->devices[earlier].hardware_id) == 0) {
                memset(current, 0, sizeof(*current));
                return false;
            }
        panel_device_credentials_t *target = &current->devices[index];
        memcpy(target->hardware_id, source->hardware_id,
               sizeof(source->hardware_id));
        memcpy(target->display_name, source->display_name,
               sizeof(source->display_name));
        memcpy(target->host, source->host, sizeof(source->host));
        target->port = source->port;
        target->dashboard_configured = source->dashboard_configured;
        memcpy(target->username, source->username, sizeof(source->username));
        memcpy(target->password, source->password, sizeof(source->password));
        // Schema 2 had no firmware field. Zero means truthfully unknown until
        // a later authenticated identity match observes current mDNS metadata.
    }
    return true;
}
