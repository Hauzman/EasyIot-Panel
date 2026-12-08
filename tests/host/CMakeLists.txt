cmake_minimum_required(VERSION 3.16)
project(easyiot_panel_host_tests LANGUAGES C CXX)

enable_testing()

# panel_storage.h exposes the persisted display-timeout type, so storage model
# suites need this public include even when they do not exercise power policy.
include_directories(../../components/panel_display_power/include)

add_executable(wifi_policy_test
    test_wifi_policy.cpp
    ../../components/panel_wifi/wifi_policy.c)
target_include_directories(wifi_policy_test PRIVATE
    ../../components/panel_wifi/include)
target_compile_options(wifi_policy_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(wifi_policy_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)

add_test(NAME wifi_policy COMMAND wifi_policy_test)

add_executable(wifi_registry_test
    test_wifi_registry.cpp
    ../../components/panel_storage/wifi_registry.c)
target_include_directories(wifi_registry_test PRIVATE
    ../../components/panel_storage/include)
target_compile_options(wifi_registry_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(wifi_registry_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME wifi_registry COMMAND wifi_registry_test)

add_executable(panel_portal_form_test
    test_panel_portal_form.cpp
    ../../components/panel_portal/panel_portal_form.c)
target_include_directories(panel_portal_form_test PRIVATE
    ../../components/panel_portal/include)
target_compile_options(panel_portal_form_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_portal_form_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME panel_portal_form COMMAND panel_portal_form_test)

add_executable(panel_portal_html_test
    test_panel_portal_html.cpp
    ../../components/panel_portal/panel_portal_html.c)
target_include_directories(panel_portal_html_test PRIVATE
    ../../components/panel_portal/include)
target_compile_options(panel_portal_html_test PRIVATE
    -Wall -Wextra -Werror)
set_target_properties(panel_portal_html_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME panel_portal_html COMMAND panel_portal_html_test)

add_executable(panel_portal_dns_test
    test_panel_portal_dns.cpp
    ../../components/panel_portal/panel_portal_dns.c)
target_include_directories(panel_portal_dns_test PRIVATE
    ../../components/panel_portal/include)
target_compile_options(panel_portal_dns_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_portal_dns_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME panel_portal_dns COMMAND panel_portal_dns_test)

add_executable(panel_portal_access_test
    test_panel_portal_access.cpp
    ../../components/panel_portal/panel_portal_access.c)
target_include_directories(panel_portal_access_test PRIVATE
    ../../components/panel_portal/include)
target_compile_options(panel_portal_access_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_portal_access_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME panel_portal_access COMMAND panel_portal_access_test)

set(IDF_PATH "$ENV{IDF_PATH}" CACHE PATH "ESP-IDF source directory")
if(NOT EXISTS "${IDF_PATH}/components/json/cJSON/cJSON.c")
    message(FATAL_ERROR "Set IDF_PATH to the ESP-IDF 5.1.x source directory")
endif()
add_executable(easyiot_protocol_test
    test_easyiot_protocol.cpp
    ../../components/easyiot_protocol/easyiot_protocol.c
    ../../components/easyiot_protocol/easyiot_feature.c
    ${IDF_PATH}/components/json/cJSON/cJSON.c)
target_include_directories(easyiot_protocol_test PRIVATE
    ../../components/easyiot_protocol/include
    ${IDF_PATH}/components/json/cJSON)
target_compile_options(easyiot_protocol_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(easyiot_protocol_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME easyiot_protocol COMMAND easyiot_protocol_test)

add_executable(panel_update_metadata_test
    test_panel_update_metadata.cpp
    ../../components/panel_updates/panel_update_metadata.c
    ../../components/easyiot_protocol/easyiot_protocol.c
    ../../components/easyiot_protocol/easyiot_feature.c
    ${IDF_PATH}/components/json/cJSON/cJSON.c)
target_include_directories(panel_update_metadata_test PRIVATE
    ../../components/panel_updates/include
    ../../components/easyiot_protocol/include
    ${IDF_PATH}/components/json/cJSON)
target_compile_options(panel_update_metadata_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_update_metadata_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME panel_update_metadata COMMAND panel_update_metadata_test)

add_executable(board_update_policy_test
    test_board_update_policy.cpp
    ../../components/panel_updates/panel_update_metadata.c
    ../../components/easyiot_protocol/easyiot_protocol.c
    ../../components/easyiot_protocol/easyiot_feature.c
    ${IDF_PATH}/components/json/cJSON/cJSON.c)
target_include_directories(board_update_policy_test PRIVATE
    ../../components/panel_controller/include
    ../../components/panel_updates/include
    ../../components/easyiot_session/include
    ../../components/easyiot_protocol/include
    ${IDF_PATH}/components/json/cJSON)
target_compile_options(board_update_policy_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(board_update_policy_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME board_update_policy COMMAND board_update_policy_test)

add_executable(easyiot_sse_test
    test_easyiot_sse.cpp
    ../../components/easyiot_protocol/easyiot_sse.c)
target_include_directories(easyiot_sse_test PRIVATE
    ../../components/easyiot_protocol/include)
target_compile_options(easyiot_sse_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(easyiot_sse_test PROPERTIES
    C_STANDARD 11
    CXX_STANDARD 17)
add_test(NAME easyiot_sse COMMAND easyiot_sse_test)

add_executable(discovery_normalize_test
    test_discovery_normalize.cpp
    ../../components/easyiot_discovery/discovery_normalize.c)
target_include_directories(discovery_normalize_test PRIVATE
    ../../components/easyiot_discovery/include)
target_compile_options(discovery_normalize_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(discovery_normalize_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME discovery_normalize COMMAND discovery_normalize_test)

add_executable(session_policy_test
    test_session_policy.cpp
    ../../components/easyiot_session/session_policy.c)
target_include_directories(session_policy_test PRIVATE
    ../../components/easyiot_session/include)
target_compile_options(session_policy_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(session_policy_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME session_policy COMMAND session_policy_test)

add_executable(panel_debug_trace_test
    test_panel_debug_trace.cpp
    ../../components/panel_controller/panel_debug_trace.c)
target_include_directories(panel_debug_trace_test PRIVATE
    ../../components/panel_controller/include
    ../../components/easyiot_session/include)
target_compile_options(panel_debug_trace_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_debug_trace_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_debug_trace COMMAND panel_debug_trace_test)

add_executable(dashboard_layout_test
    test_dashboard_layout.cpp
    ../../components/panel_ui/dashboard_layout.c)
target_include_directories(dashboard_layout_test PRIVATE
    ../../components/panel_ui/include)
target_compile_options(dashboard_layout_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(dashboard_layout_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME dashboard_layout COMMAND dashboard_layout_test)

add_executable(dashboard_model_test
    test_dashboard_model.cpp
    ../../components/panel_ui/dashboard_model.c
    ../../components/easyiot_protocol/easyiot_protocol.c
    ../../components/easyiot_protocol/easyiot_feature.c
    ${IDF_PATH}/components/json/cJSON/cJSON.c)
target_include_directories(dashboard_model_test PRIVATE
    ../../components/panel_ui/include
    ../../components/easyiot_protocol/include
    ${IDF_PATH}/components/json/cJSON)
target_compile_options(dashboard_model_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(dashboard_model_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME dashboard_model COMMAND dashboard_model_test)

add_executable(panel_feature_visual_test
    test_panel_feature_visual.cpp
    ../../components/panel_ui/panel_feature_visual.c
    ../../components/easyiot_protocol/easyiot_feature.c)
target_include_directories(panel_feature_visual_test PRIVATE
    ../../components/panel_ui/include
    ../../components/easyiot_protocol/include)
target_compile_options(panel_feature_visual_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_feature_visual_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_feature_visual COMMAND panel_feature_visual_test)

add_executable(panel_startup_test
    test_panel_startup.cpp
    ../../components/panel_ui/panel_startup.c)
target_include_directories(panel_startup_test PRIVATE
    ../../components/panel_ui/include ../../components/panel_wifi/include)
target_compile_options(panel_startup_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_startup_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_startup COMMAND panel_startup_test)

add_executable(panel_clock_test
    test_panel_clock.cpp
    ../../components/panel_ui/panel_clock.c)
target_include_directories(panel_clock_test PRIVATE
    ../../components/panel_ui/include)
target_compile_options(panel_clock_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_clock_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_clock COMMAND panel_clock_test)

add_executable(panel_timezone_test
    test_panel_timezone.cpp
    ../../components/panel_time/panel_timezone.c)
target_include_directories(panel_timezone_test PRIVATE
    ../../components/panel_time/include)
target_compile_options(panel_timezone_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_timezone_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_timezone COMMAND panel_timezone_test)

add_executable(panel_display_power_test
    test_panel_display_power.cpp
    ../../components/panel_display_power/panel_display_power.c)
target_include_directories(panel_display_power_test PRIVATE
    ../../components/panel_display_power/include)
target_compile_options(panel_display_power_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_display_power_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_display_power COMMAND panel_display_power_test)

add_executable(panel_ui_policy_test
    test_panel_ui_policy.cpp
    ../../components/panel_ui/panel_ui_policy.c)
target_include_directories(panel_ui_policy_test PRIVATE
    ../../components/panel_ui/include
    ../../components/easyiot_discovery/include
    ../../components/easyiot_session/include
    ../../components/panel_wifi/include)
target_compile_options(panel_ui_policy_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_ui_policy_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_ui_policy COMMAND panel_ui_policy_test)

add_executable(panel_board_batch_test
    test_board_batch.c
    ../../components/panel_ui/panel_board_batch_policy.c)
target_include_directories(panel_board_batch_test PRIVATE
    ../../components/panel_ui/include
    ../../components/panel_storage/include
    ../../components/panel_updates/include
    ../../components/panel_time/include
    ../../components/easyiot_discovery/include
    ../../components/easyiot_session/include
    ../../components/easyiot_protocol/include
    ../../components/panel_wifi/include)
target_compile_options(panel_board_batch_test PRIVATE -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_board_batch_test PROPERTIES C_STANDARD 11)
add_test(NAME panel_board_batch COMMAND panel_board_batch_test)

add_executable(panel_device_metadata_test
    test_panel_device_metadata.cpp
    ../../components/panel_ui/panel_device_metadata.c)
target_include_directories(panel_device_metadata_test PRIVATE
    ../../components/panel_ui/include)
target_compile_options(panel_device_metadata_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_device_metadata_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_device_metadata COMMAND panel_device_metadata_test)

add_executable(panel_theme_palette_test
    test_panel_theme_palette.cpp
    ../../components/panel_ui/panel_theme_palette.c)
target_include_directories(panel_theme_palette_test PRIVATE
    ../../components/panel_ui/include
    ../../components/panel_storage/include
    ../../components/panel_time/include)
target_compile_options(panel_theme_palette_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_theme_palette_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_theme_palette COMMAND panel_theme_palette_test)

add_executable(device_registry_migration_test
    test_device_registry_migration.cpp
    ../../components/panel_storage/device_registry_migration.c)
target_include_directories(device_registry_migration_test PRIVATE
    ../../components/panel_storage
    ../../components/panel_storage/include
    ../../components/panel_time/include
    ../../components/easyiot_protocol/include)
target_compile_options(device_registry_migration_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(device_registry_migration_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME device_registry_migration COMMAND device_registry_migration_test)

add_executable(dashboard_registry_test
    test_dashboard_registry.cpp
    ../../components/panel_storage/dashboard_registry.c
    ../../components/easyiot_protocol/easyiot_feature.c)
target_include_directories(dashboard_registry_test PRIVATE
    ../../components/panel_storage/include
    ../../components/panel_time/include
    ../../components/easyiot_protocol/include
    ../../components/easyiot_session/include)
target_compile_options(dashboard_registry_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(dashboard_registry_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME dashboard_registry COMMAND dashboard_registry_test)

add_executable(panel_environment_protocol_test
    test_panel_environment_protocol.cpp
    ../../components/panel_environment/panel_environment_protocol.c)
target_include_directories(panel_environment_protocol_test PRIVATE
    ../../components/panel_environment/include)
target_compile_options(panel_environment_protocol_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_environment_protocol_test PROPERTIES
    C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_environment_protocol COMMAND panel_environment_protocol_test)

add_subdirectory(touchscreen)
