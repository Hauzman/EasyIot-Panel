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

add_executable(discovery_normalize_test
    test_discovery_normalize.cpp
    ../../components/easyiot_discovery/discovery_normalize.c)
target_include_directories(discovery_normalize_test PRIVATE
    ../../components/easyiot_discovery/include)
target_compile_options(discovery_normalize_test PRIVATE
    -Wall -Wextra -Werror -Wpedantic)
set_target_properties(discovery_normalize_test PROPERTIES C_STANDARD 11 CXX_STANDARD 17)
add_test(NAME discovery_normalize COMMAND discovery_normalize_test)
