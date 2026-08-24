cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/third_party/seeed_indicator_sdk/components")
set(EXCLUDE_COMPONENTS
    LoRaWAN
    liblorahub
    radio_drivers
    smtc_ral)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

set(PROJECT_VER "0.1.0")
project(easyiot_panel)

# Seeed SDK v1.1.0 assumes fixed-width integers use int-compatible printf
# types in several components. Keep this compatibility exception confined to
# Seeed-owned targets; project sources retain ESP-IDF's normal warning policy.
foreach(seeed_component IN ITEMS
        bsp
        bus
        i2c_devices
        iot_button
        lora
        lvgl)
    idf_component_get_property(seeed_component_lib ${seeed_component} COMPONENT_LIB)
    target_compile_options(${seeed_component_lib} PRIVATE -Wno-error=format)
endforeach()
