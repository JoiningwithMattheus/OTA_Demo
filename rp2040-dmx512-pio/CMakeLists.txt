cmake_minimum_required(VERSION 3.13)

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(dmx512_pio C CXX ASM)

pico_sdk_init()

add_executable(dmx512
    main.c
)

pico_generate_pio_header(dmx512 ${CMAKE_CURRENT_LIST_DIR}/dmx.pio)

target_link_libraries(dmx512
    pico_stdlib
    hardware_pio
)

pico_add_extra_outputs(dmx512)
