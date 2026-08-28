#include <cassert>
#include <cstdio>
#include <cstring>

#include "wifi_registry.h"

static panel_wifi_credentials_t credentials(const char *ssid,
                                            const char *password)
{
    panel_wifi_credentials_t value{};
    std::strncpy(value.ssid, ssid, sizeof(value.ssid) - 1);
    std::strncpy(value.password, password, sizeof(value.password) - 1);
    return value;
}

int main()
{
    panel_wifi_registry_t registry{};
    assert(panel_wifi_registry_valid(&registry));

    const auto office = credentials("office", "office-password");
    panel_wifi_registry_t updated{};
    assert(panel_wifi_registry_upsert(&registry, &office, &updated));
    assert(updated.count == 1);
    assert(std::strcmp(updated.networks[0].ssid, "office") == 0);

    registry = updated;
    const auto home = credentials("home", "home-password");
    assert(panel_wifi_registry_upsert(&registry, &home, &updated));
    assert(updated.count == 2);
    assert(std::strcmp(updated.networks[0].ssid, "home") == 0);
    assert(std::strcmp(updated.networks[1].ssid, "office") == 0);

    registry = updated;
    const auto office_changed = credentials("office", "new-password");
    assert(panel_wifi_registry_upsert(&registry, &office_changed, &updated));
    assert(updated.count == 2);
    assert(std::strcmp(updated.networks[0].ssid, "office") == 0);
    assert(std::strcmp(updated.networks[0].password, "new-password") == 0);
    assert(std::strcmp(updated.networks[1].ssid, "home") == 0);

    registry = updated;
    for (int index = 0; index < 4; ++index) {
        char ssid[8];
        std::snprintf(ssid, sizeof(ssid), "extra%d", index);
        const auto extra = credentials(ssid, "password");
        assert(panel_wifi_registry_upsert(&registry, &extra, &updated));
        registry = updated;
    }
    assert(registry.count == PANEL_WIFI_CREDENTIAL_MAX);
    assert(std::strcmp(registry.networks[0].ssid, "extra3") == 0);
    assert(std::strcmp(registry.networks[3].ssid, "extra0") == 0);

    bool removed = false;
    assert(panel_wifi_registry_remove(&registry, "extra1", &updated,
                                      &removed));
    assert(removed);
    assert(updated.count == 3);
    for (uint8_t index = 0; index < updated.count; ++index)
        assert(std::strcmp(updated.networks[index].ssid, "extra1") != 0);

    registry = updated;
    assert(panel_wifi_registry_remove(&registry, "missing", &updated,
                                      &removed));
    assert(!removed);
    assert(updated.count == registry.count);

    panel_wifi_registry_t invalid = registry;
    invalid.count = PANEL_WIFI_CREDENTIAL_MAX + 1;
    assert(!panel_wifi_registry_valid(&invalid));
    invalid = registry;
    invalid.count = 2;
    invalid.networks[1] = invalid.networks[0];
    assert(!panel_wifi_registry_valid(&invalid));

    const char *visible[] = {"unknown", "extra2", "extra3"};
    const int8_t rssi[] = {-20, -41, -72};
    assert(panel_wifi_registry_select_visible(
               &registry, visible, rssi, 3, nullptr) == 1);
    assert(panel_wifi_registry_select_visible(
               &registry, visible, rssi, 3, "extra2") == 0);
    assert(panel_wifi_registry_select_visible(
               &registry, visible, rssi, 1, nullptr) == -1);
    assert(panel_wifi_registry_select_visible(
               &registry, nullptr, nullptr, 0, nullptr) == -1);
    const char *equal_visible[] = {"extra2", "extra3"};
    const int8_t equal_rssi[] = {-50, -50};
    assert(panel_wifi_registry_select_visible(
               &registry, equal_visible, equal_rssi, 2, nullptr) == 0);

    panel_wifi_credentials_t unterminated{};
    std::memset(unterminated.ssid, 'x', sizeof(unterminated.ssid));
    assert(!panel_wifi_credentials_valid(&unterminated));
    return 0;
}
