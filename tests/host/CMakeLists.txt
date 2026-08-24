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
