cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "Set PICO_SDK_PATH to your pico-sdk folder before running CMake.")
endif()

include("$ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake")

project(usb_button_keyboard C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(usb_button_keyboard
    main.c
    usb_descriptors.c
)

target_include_directories(usb_button_keyboard PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(usb_button_keyboard PRIVATE
    pico_stdlib
    pico_unique_id
    tinyusb_device
    tinyusb_board
)

pico_add_extra_outputs(usb_button_keyboard)
