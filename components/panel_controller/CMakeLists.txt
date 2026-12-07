idf_component_register(
    SRCS "panel_controller.cpp" "panel_debug_trace.c" "panel_ota_boot.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES app_update panel_updates
    REQUIRES easyiot_discovery easyiot_session esp_app_format esp_system
             esp_timer panel_environment panel_platform panel_storage panel_ui
             panel_display_power panel_time panel_wifi)
