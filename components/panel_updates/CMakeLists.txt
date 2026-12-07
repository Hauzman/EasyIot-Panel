idf_component_register(
    SRCS "panel_update_metadata.c" "panel_updates.c" "panel_install.c"
    EMBED_TXTFILES "ota_public.pem"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES easyiot_protocol esp_http_client esp_timer heap json mbedtls app_update)
