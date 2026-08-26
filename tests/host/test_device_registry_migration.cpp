#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "device_registry_migration.h"

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

static panel_device_registry_v2_t valid_registry()
{
    panel_device_registry_v2_t registry{};
    registry.count = 1;
    auto &device = registry.devices[0];
    std::strcpy(device.hardware_id, "board-a");
    std::strcpy(device.display_name, "Office board");
    std::strcpy(device.host, "192.0.2.10");
    device.port = 80;
    device.dashboard_configured = true;
    std::strcpy(device.username, "fixture-user");
    std::strcpy(device.password, "fixture-password");
    return registry;
}

int main()
{
    panel_device_registry_v2_t legacy = valid_registry();
    panel_device_registry_t migrated{};
    require(panel_device_registry_migrate_v2(&legacy, &migrated) &&
                migrated.count == 1 &&
                std::strcmp(migrated.devices[0].hardware_id, "board-a") == 0 &&
                std::strcmp(migrated.devices[0].display_name,
                            "Office board") == 0 &&
                std::strcmp(migrated.devices[0].host, "192.0.2.10") == 0 &&
                migrated.devices[0].port == 80 &&
                migrated.devices[0].dashboard_configured &&
                std::strcmp(migrated.devices[0].username,
                            "fixture-user") == 0 &&
                std::strcmp(migrated.devices[0].password,
                            "fixture-password") == 0 &&
                migrated.devices[0].firmware[0] == '\0',
            "schema-2 migration must preserve reconnect/auth data and leave "
            "new firmware metadata unknown");

    legacy = valid_registry();
    legacy.count = PANEL_DEVICE_CREDENTIAL_MAX + 1;
    require(!panel_device_registry_migrate_v2(&legacy, &migrated) &&
                migrated.count == 0,
            "oversized legacy registries must fail closed and clear output");

    legacy = valid_registry();
    std::memset(legacy.devices[0].hardware_id, 'x',
                sizeof(legacy.devices[0].hardware_id));
    require(!panel_device_registry_migrate_v2(&legacy, &migrated) &&
                migrated.count == 0,
            "unterminated legacy identifiers must fail closed");

    legacy = valid_registry();
    legacy.count = 2;
    legacy.devices[1] = legacy.devices[0];
    require(!panel_device_registry_migrate_v2(&legacy, &migrated) &&
                migrated.count == 0,
            "duplicate hardware IDs must fail closed during migration");

    legacy = valid_registry();
    legacy.devices[0].username[0] = '\0';
    require(!panel_device_registry_migrate_v2(&legacy, &migrated) &&
                migrated.count == 0,
            "a legacy password without username must fail closed");
    return 0;
}
