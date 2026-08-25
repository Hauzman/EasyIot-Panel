idf_component_register(
    SRCS "panel_environment.c" "panel_environment_protocol.c"
    INCLUDE_DIRS "include"
    REQUIRES driver esp_timer)
