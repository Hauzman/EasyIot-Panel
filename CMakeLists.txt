cmake_minimum_required(VERSION 3.16)

# The milestone changes only for a coherent release. Local build identity follows
# the Wire Cutter convention and uses the number of commits reachable from HEAD.
file(READ "${CMAKE_CURRENT_LIST_DIR}/version.txt" PANEL_VERSION_CONTENT)
string(STRIP "${PANEL_VERSION_CONTENT}" PANEL_VERSION_BASE)
if(NOT PANEL_VERSION_BASE MATCHES "^[0-9]+\.[0-9]+\.[0-9]+$")
    message(FATAL_ERROR "version.txt must contain one semantic version")
endif()
# `file(READ)` does not make this metadata input a generator dependency on all
# supported CMake versions. Track it explicitly so a version bump cannot leave
# an incrementally built binary with the previous embedded identity.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/version.txt")
execute_process(
    COMMAND git rev-list --count HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE PANEL_BUILD_NUMBER
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE PANEL_BUILD_NUMBER_RESULT)
if(NOT PANEL_BUILD_NUMBER_RESULT EQUAL 0 OR
   NOT PANEL_BUILD_NUMBER MATCHES "^[0-9]+$")
    set(PANEL_BUILD_NUMBER "0")
    message(WARNING "Git build number unavailable; using 0")
endif()
set(PROJECT_VER "${PANEL_VERSION_BASE}+${PANEL_BUILD_NUMBER}")

# Reconfigure when HEAD moves so an incremental build cannot retain the previous
# +XX identity after a commit. HEAD itself changes on branch switches; the loose
# symbolic ref changes on commits made on the current branch.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/.git/HEAD")
execute_process(
    COMMAND git symbolic-ref -q HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE PANEL_GIT_HEAD_REF
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE PANEL_GIT_HEAD_REF_RESULT)
if(PANEL_GIT_HEAD_REF_RESULT EQUAL 0 AND PANEL_GIT_HEAD_REF)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/.git/${PANEL_GIT_HEAD_REF}")
endif()

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/third_party/seeed_indicator_sdk/components")
set(EXCLUDE_COMPONENTS
    LoRaWAN
    liblorahub
    radio_drivers
    smtc_ral)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(easyiot_panel)

# Keep the configure output useful and safe. This summary contains build facts
# only; never add discovered endpoints, network identity, or credentials here.
message(STATUS "")
message(STATUS "EasyIot-Panel configuration")
message(STATUS "  Firmware version      : ${PROJECT_VER}")
message(STATUS "  Milestone / build     : ${PANEL_VERSION_BASE} / ${PANEL_BUILD_NUMBER}")
message(STATUS "  ESP-IDF target        : ${IDF_TARGET}")
message(STATUS "  Hardware              : SenseCAP Indicator D1S / D1L / D1Pro")
if(CONFIG_LCD_BOARD_SENSECAP_INDICATOR_D1L)
    message(STATUS "  BSP profile           : Legacy D1L/D1Pro with LoRa initialization; select D1/D1S for the shared image")
endif()
message(STATUS "  Application MCU       : ESP32-S3")
message(STATUS "  Display / UI          : 480x480 / LVGL")
message(STATUS "  Local discovery       : mDNS _bhonofre._tcp")
message(STATUS "  Local device API      : HTTP Digest + SSE")
message(STATUS "  Cloud dependency      : disabled")
message(STATUS "  Saved Wi-Fi networks  : 4 / strongest available")
message(STATUS "  Device credential NVS : enabled (not flash-encrypted)")
message(STATUS "  RP2040 firmware       : unchanged")
message(STATUS "  mDNS / manual endpoint: enabled / enabled")
message(STATUS "  Digest / SSE live     : enabled / enabled")
message(STATUS "  Session / tile limits : 8 devices / 9 dashboard features")
message(STATUS "  Dashboard persistence : enabled")
message(STATUS "  Phone setup portal    : temporary WPA2 AP + local HTTP/DNS")
message(STATUS "  Clock / timezone      : optional NTP / persisted presets")
message(STATUS "  Display power         : top button / persisted idle off")
if(CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS)
    message(STATUS "  Verbose diagnostics   : enabled")
else()
    message(STATUS "  Verbose diagnostics   : disabled")
endif()
message(STATUS "  Sensors               : EasyIot climate SSE + local RP2040 COBS")
message(STATUS "  Panel OTA              : signed updates on rollback-enabled two-slot panels")
message(STATUS "")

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
