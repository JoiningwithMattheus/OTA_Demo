# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()

set(sdkVersion 2.3.0)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.0)

set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if(EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================

cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico_w CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(pico_w_ota_demo C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_library(ota_common
    ota/ota_flash.c
    ota/ota_metadata.c
    include/ota_manager.h
    include/ota_config.h
    ota/ota_flash.h
    ota/ota_network.h
    app/self_test.h
)

target_include_directories(ota_common PUBLIC include)

target_link_libraries(ota_common
    pico_stdlib
    pico_flash
    hardware_flash
)

add_executable(app_slot_a
    app/main.c
    app/self_test.c
    ota/ota_manager.c
    ota/ota_network.c
)

target_include_directories(app_slot_a PRIVATE
    include
    app
    ota
)

target_link_libraries(app_slot_a
    ota_common
    pico_stdlib
    pico_cyw43_arch_lwip_threadsafe_background
    pico_lwip_http
)

target_compile_definitions(app_slot_a PRIVATE
    FW_VERSION_STRING="1.0.0"
    FW_VERSION_NUMBER=100
    FW_DEMO_BLINK_COUNT=1
    FORCE_SELF_TEST_FAIL=0
)

pico_add_linker_script_override_path(
    app_slot_a
    ${CMAKE_SOURCE_DIR}/linker/slot_a
    FILES memory_flash.incl section_boot2.incl
)

pico_enable_stdio_usb(app_slot_a 1)
pico_enable_stdio_uart(app_slot_a 0)
pico_add_extra_outputs(app_slot_a)

add_executable(app_slot_b
    app/main.c
    app/self_test.c
    ota/ota_manager.c
    ota/ota_network.c
)

target_include_directories(app_slot_b PRIVATE
    include
    app
    ota
)

target_link_libraries(app_slot_b
    ota_common
    pico_stdlib
    pico_cyw43_arch_lwip_threadsafe_background
    pico_lwip_http
)

target_compile_definitions(app_slot_b PRIVATE
    FW_VERSION_STRING="2.0.0"
    FW_VERSION_NUMBER=200
    FW_DEMO_BLINK_COUNT=1
    FORCE_SELF_TEST_FAIL=0
)

pico_add_linker_script_override_path(
    app_slot_b
    ${CMAKE_SOURCE_DIR}/linker/slot_b
    FILES memory_flash.incl section_boot2.incl
)

pico_enable_stdio_usb(app_slot_b 1)
pico_enable_stdio_uart(app_slot_b 0)
pico_add_extra_outputs(app_slot_b)


add_executable(ssbl
    bootloader/ssbl.c
    bootloader/boot_metadata.c
    include/boot_metadata.h
)

target_include_directories(ssbl PRIVATE
    include
    bootloader
)

target_link_libraries(ssbl
    ota_common
    pico_stdlib
    hardware_flash
)

pico_add_linker_script_override_path(
    ssbl
    ${CMAKE_SOURCE_DIR}/linker/ssbl
    FILES memory_flash.incl
)

pico_enable_stdio_usb(ssbl 1)
pico_enable_stdio_uart(ssbl 0)
pico_add_extra_outputs(ssbl)