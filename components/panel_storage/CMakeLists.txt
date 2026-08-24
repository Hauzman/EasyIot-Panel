idf_component_register(
    SRCS "panel_storage.c" "dashboard_registry.c"
    INCLUDE_DIRS "include"
    REQUIRES easyiot_protocol nvs_flash)
