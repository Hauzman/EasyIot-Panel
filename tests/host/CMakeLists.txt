cmake_minimum_required(VERSION 3.16)
project(easyiot_panel_host_tests LANGUAGES C CXX)

enable_testing()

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

set(IDF_PATH "$ENV{IDF_PATH}" CACHE PATH "ESP-IDF source directory")
if(NOT EXISTS "${IDF_PATH}/components/json/cJSON/cJSON.c")
    message(FATAL_ERROR "Set IDF_PATH to the ESP-IDF 5.1.x source directory")
endif()
add_executable(easyiot_protocol_test
    test_easyiot_protocol.cpp
    ../../components/easyiot_protocol/easyiot_protocol.c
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
    ../../components/panel_ui/panel_feature_visual.c)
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
    ../../components/panel_ui/include)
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

add_executable(panel_ui_policy_test
    test_panel_ui_policy.cpp
    ../../components/panel_ui/panel_ui_policy.c)
target_include_directories(panel_ui_policy_test PRIVATE
    ../../components/panel_ui/include
    ../../components/easyiot_session/include)
target_compile_options(panel_ui_policy_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(panel_ui_policy_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME panel_ui_policy COMMAND panel_ui_policy_test)

add_executable(dashboard_registry_test
    test_dashboard_registry.cpp
    ../../components/panel_storage/dashboard_registry.c)
target_include_directories(dashboard_registry_test PRIVATE
    ../../components/panel_storage/include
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
