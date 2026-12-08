set(components "${CMAKE_CURRENT_LIST_DIR}/../../../components")
set(lvgl "${CMAKE_CURRENT_LIST_DIR}/../../../third_party/seeed_indicator_sdk/components/lvgl")
file(GLOB_RECURSE lv_sources CONFIGURE_DEPENDS "${lvgl}/src/*.c")
add_library(touchscreen_lvgl STATIC ${lv_sources})
target_include_directories(touchscreen_lvgl PUBLIC "${lvgl}")
target_compile_definitions(touchscreen_lvgl PUBLIC LV_CONF_SKIP=1 LV_COLOR_DEPTH=16
    LV_MEM_CUSTOM=1 LV_FONT_MONTSERRAT_16=1 LV_FONT_MONTSERRAT_20=1 LV_FONT_MONTSERRAT_28=1)

file(GLOB ui_sources CONFIGURE_DEPENDS "${components}/panel_ui/*.c")
add_executable(touchscreen_test test_touchscreen.c ${ui_sources}
    "${components}/panel_storage/dashboard_registry.c"
    "${components}/panel_environment/panel_environment_protocol.c"
    "${components}/panel_display_power/panel_display_power.c"
    "${components}/panel_time/panel_timezone.c"
    "${components}/easyiot_session/session_policy.c"
    "${components}/easyiot_protocol/easyiot_feature.c"
    "${components}/easyiot_protocol/easyiot_protocol.c"
    "${IDF_PATH}/components/json/cJSON/cJSON.c")
target_compile_features(touchscreen_test PRIVATE c_std_11)
target_include_directories(touchscreen_test PRIVATE port
    "${IDF_PATH}/components/esp_common/include" "${IDF_PATH}/components/esp_app_format/include"
    "${IDF_PATH}/components/json/cJSON")
foreach(component panel_ui panel_storage panel_environment panel_display_power panel_time
                  easyiot_session easyiot_protocol easyiot_discovery panel_wifi panel_updates)
    target_include_directories(touchscreen_test PRIVATE "${components}/${component}/include")
endforeach()
target_link_libraries(touchscreen_test PRIVATE touchscreen_lvgl m)

include(CheckSymbolExists)
check_symbol_exists(strlcpy "string.h" HAVE_HOST_STRLCPY)
if(NOT HAVE_HOST_STRLCPY)
    set(bsd "${IDF_PATH}/components/spi_flash/sim/stubs/bsd")
    target_sources(touchscreen_test PRIVATE "${bsd}/strlcpy.c")
    target_include_directories(touchscreen_test PRIVATE "${bsd}/include")
    target_compile_options(touchscreen_test PRIVATE -include "${CMAKE_CURRENT_LIST_DIR}/port/bsd_compat.h")
endif()
add_test(NAME touchscreen_navigation COMMAND touchscreen_test)
