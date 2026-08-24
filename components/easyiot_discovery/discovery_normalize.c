#include "easyiot_discovery.h"
#include <string.h>

enum { EASYIOT_DISCOVERY_ATTEMPT_MAX = 2 };

bool easyiot_discovery_should_retry(size_t completed_attempts,
                                    size_t accepted_results)
{
    return accepted_results == 0 &&
           completed_attempts < EASYIOT_DISCOVERY_ATTEMPT_MAX;
}

static void strip_dot(char *text)
{
    size_t length = strlen(text);
    while (length && text[length - 1] == '.') text[--length] = '\0';
}

bool easyiot_discovery_add(easyiot_discovery_list_t *list,
                           const easyiot_discovered_device_t *candidate)
{
    if (!list || !candidate || !candidate->instance[0] ||
        !candidate->hostname[0] || !candidate->port) return false;
    easyiot_discovered_device_t item = *candidate;
    strip_dot(item.hostname);
    if (!item.hostname[0]) return false;
    for (size_t i = 0; i < list->count; ++i) {
        easyiot_discovered_device_t *current = &list->devices[i];
        bool same = item.hardware_id[0] && current->hardware_id[0]
                        ? strcmp(item.hardware_id, current->hardware_id) == 0
                        : item.port == current->port &&
                          strcmp(item.hostname, current->hostname) == 0;
        if (same) {
            *current = item;
            return true;
        }
    }
    if (list->count >= EASYIOT_DISCOVERY_MAX) return false;
    list->devices[list->count++] = item;
    return true;
}
