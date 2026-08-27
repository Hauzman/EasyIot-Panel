idf_component_register(
    SRCS "panel_platform.c"
    INCLUDE_DIRS "include"
    REQUIRES bsp lvgl esp_timer panel_display_power)
