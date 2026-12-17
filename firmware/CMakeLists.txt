# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(guitar_synth C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# The firmware itself. Drivers and portable code get added to these sources.
add_executable(guitar_synth main.cpp core/chord_page.cpp core/chords.cpp core/controller.cpp core/debounce.cpp
        core/keys.cpp
        core/looper.cpp
        core/pattern_page.cpp
        core/patterns.cpp core/player.cpp core/scale_page.cpp
        core/sound_page.cpp core/string_bank.cpp core/soft_clip.cpp hw/i2s.cpp hw/oled.cpp
        hw/switches.cpp core/record.cpp hw/storage.cpp)
target_link_libraries(guitar_synth pico_multicore pico_flash hardware_flash)

# Small programs that each check one piece of hardware.
add_executable(oled_text examples/oled_text.cpp hw/oled.cpp)
add_executable(oled_two_lines examples/oled_two_lines.cpp hw/oled.cpp)
add_executable(oled_bold examples/oled_bold.cpp hw/oled.cpp)
add_executable(oled_screens examples/oled_screens.cpp hw/oled.cpp)
add_executable(oled_boot examples/oled_boot.cpp hw/oled.cpp)
add_executable(ks_timing examples/ks_timing.cpp core/string_bank.cpp hw/oled.cpp)
add_executable(i2s_tone examples/i2s_tone.cpp hw/i2s.cpp)

foreach (target guitar_synth i2s_tone)
    pico_generate_pio_header(${target} ${CMAKE_CURRENT_LIST_DIR}/hw/i2s.pio)
    target_link_libraries(${target} hardware_pio hardware_dma hardware_clocks)
endforeach ()

foreach (target guitar_synth oled_text oled_two_lines oled_bold oled_screens oled_boot ks_timing i2s_tone)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_LIST_DIR})
    target_link_libraries(${target} pico_stdlib hardware_i2c)

    # Print over USB serial, not the UART pins.
    pico_enable_stdio_usb(${target} 1)
    pico_enable_stdio_uart(${target} 0)

    pico_add_extra_outputs(${target})
endforeach ()
