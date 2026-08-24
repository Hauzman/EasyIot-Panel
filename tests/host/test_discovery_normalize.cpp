#include <cassert>
#include <cstdio>
#include <cstring>
#include "easyiot_discovery.h"

int main()
{
    easyiot_discovery_list_t list{};
    easyiot_discovered_device_t first{};
    std::strcpy(first.instance, "fan");
    std::strcpy(first.hostname, "fan.local.");
    std::strcpy(first.hardware_id, "123");
    first.port = 80;
    assert(easyiot_discovery_add(&list, &first));
    assert(list.count == 1);
    assert(std::strcmp(list.devices[0].hostname, "fan.local") == 0);

    easyiot_discovered_device_t renamed = first;
    std::strcpy(renamed.instance, "office-fan");
    std::strcpy(renamed.hostname, "office-fan.local.");
    assert(easyiot_discovery_add(&list, &renamed));
    assert(list.count == 1);
    assert(std::strcmp(list.devices[0].instance, "office-fan") == 0);

    easyiot_discovered_device_t invalid{};
    assert(!easyiot_discovery_add(&list, &invalid));
    for (int i = 1; i < EASYIOT_DISCOVERY_MAX; ++i) {
        easyiot_discovered_device_t item{};
        std::snprintf(item.instance, sizeof(item.instance), "device-%d", i);
        std::snprintf(item.hostname, sizeof(item.hostname), "device-%d.local", i);
        item.port = 80;
        assert(easyiot_discovery_add(&list, &item));
    }
    easyiot_discovered_device_t overflow{};
    std::strcpy(overflow.instance, "overflow");
    std::strcpy(overflow.hostname, "overflow.local");
    overflow.port = 80;
    assert(!easyiot_discovery_add(&list, &overflow));
}
