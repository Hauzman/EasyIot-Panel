idf_component_register(
    SRCS "easyiot_session.c" "session_policy.c"
    INCLUDE_DIRS "include"
    REQUIRES easyiot_protocol esp_http_client esp-tls esp_system esp_timer freertos heap json
    PRIV_REQUIRES lwip)
