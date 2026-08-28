idf_component_register(
    SRCS "wifi_registry.c" "panel_storage.c" "dashboard_registry.c"
         "device_registry_migration.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    REQUIRES easyiot_protocol nvs_flash panel_display_power panel_time)
