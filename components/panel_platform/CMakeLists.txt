idf_component_register(
    SRCS "panel_platform.c"
    INCLUDE_DIRS "include"
    REQUIRES bsp lvgl esp_timer panel_display_power
    PRIV_REQUIRES esp_lcd)

# Seeed owns the RGB panel and does not expose its handle for pixel-clock control.
target_link_options(${COMPONENT_LIB} INTERFACE "LINKER:--wrap=esp_lcd_new_rgb_panel")
