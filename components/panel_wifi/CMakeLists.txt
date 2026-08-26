idf_component_register(
    SRCS "panel_wifi.c" "wifi_policy.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_event esp_netif esp_timer esp_wifi panel_portal panel_storage)
