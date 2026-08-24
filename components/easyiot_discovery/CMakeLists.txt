idf_component_register(
    SRCS "easyiot_discovery.c" "discovery_normalize.c"
    INCLUDE_DIRS "include"
    REQUIRES mdns freertos)
