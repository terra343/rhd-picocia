# The PicoCIA product firmware: one image, picocia_ls.
# Built in container/ (README.md) with the SOURCE_DATE_EPOCH README.md gives, picocia_ls.uf2 is byte for byte
# the named image whose SHA-256 README.md records.
#
# Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)

cmake_minimum_required(VERSION 3.13)

# The PicoCIA HW 1.1 (RP2350B, Arm Cortex-M33), the only board this firmware is built for.
set(PICO_PLATFORM rp2350-arm-s)
set(PICO_BOARD picocia_hw_1_1)
list(APPEND PICO_BOARD_HEADER_DIRS "${CMAKE_CURRENT_LIST_DIR}/boards")
include(pico_sdk_import.cmake)

project(trl_picocia VERSION 0.0.1 DESCRIPTION "Firmware drop-in replacement for the Commodore 64 MOS 6526 CIA on RP2350B" LANGUAGES C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
pico_sdk_init()
if(NOT PICO_SDK_VERSION_STRING STREQUAL "2.2.0")
    message(WARNING "pico-sdk ${PICO_SDK_VERSION_STRING}: the image was built with 2.2.0; another SDK builds other bytes")
endif()

add_library(trl_firmware_options INTERFACE)
target_include_directories(trl_firmware_options INTERFACE "${CMAKE_CURRENT_LIST_DIR}/include")
add_executable(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_core0.c"
    "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_core1.c" "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_adj.c"
    "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_sw_boot.c")
target_include_directories(picocia_ls PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/src/lockstep"
    "${CMAKE_CURRENT_LIST_DIR}/src/model")
target_link_libraries(picocia_ls PRIVATE
    pico_stdlib
    pico_multicore
    hardware_pio
    hardware_dma
    hardware_clocks
    hardware_vreg
    hardware_irq
    hardware_exception)
target_link_libraries(picocia_ls PRIVATE hardware_watchdog)
target_link_libraries(picocia_ls PRIVATE hardware_pwm hardware_flash)
pico_set_program_name(picocia_ls picocia)
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_wcnt_rd.pio")
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_eng_h.pio")
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_cntw.pio")
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_pcd.pio")
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_dec10.pio")
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_ass10.pio")
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_ass10n.pio")
pico_generate_pio_header(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_csqa.pio")
# The option set this image was built and tested with, here and below (the clock, 320 MHz, and core voltage, 1.30 V,
# are set for ls_core0.c). Do not change any of them: each changes the image, and read timing depends on the layout
# they produce.
# The image this tree names. The banner prints this name (src/lockstep/ls_core1.c), and README.md records the SHA-256
# of the image it names.
set(LS_IMAGE_NAME "P111-PIN88")
# The console: 0 (the release) none; 1 a USB console, the image name suffixed -con; 2 the USB device for
# picotool's reboot only, no output, suffixed -rst.
set(LS_CONSOLE 0 CACHE STRING "0: no console (the release); 1: the USB console; 2: USB reset only")
set(LS_STDIO_USB 0)
if(LS_CONSOLE EQUAL 1)
    target_compile_definitions(picocia_ls PRIVATE LS_USB_CONSOLE=1)
    string(APPEND LS_IMAGE_NAME "-con")
    set(LS_STDIO_USB 1)
elseif(LS_CONSOLE EQUAL 2)
    target_compile_definitions(picocia_ls PRIVATE LS_USB_RESET=1)
    string(APPEND LS_IMAGE_NAME "-rst")
    set(LS_STDIO_USB 1)
else()
    target_compile_definitions(picocia_ls PRIVATE PICO_PANIC_FUNCTION=ls_panic)
endif()
# picotool shows the name as the program's version: a release image has no banner to read it from.
pico_set_program_version(picocia_ls "${LS_IMAGE_NAME}")
target_compile_definitions(picocia_ls PRIVATE
    PICO_RUNTIME_SKIP_INIT_DEFAULT_ALARM_POOL=1
    PICO_CORE1_STACK_SIZE=0xA00
    "LS_IMAGE_NAME=\"${LS_IMAGE_NAME}\""
    LS_PRD_BOOTWAIT_MS=1000
    LS_BUS_PRIORITY=0x10u)
set_property(SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_core0.c" APPEND PROPERTY COMPILE_OPTIONS
    -DPICOCIA_SYS_CLOCK_KHZ=320000 -DPICOCIA_VREG=VREG_VOLTAGE_1_30)
target_compile_options(picocia_ls PRIVATE -falign-functions=16)
# PicoCIA's own functions start on a 32-byte boundary: read timing depends on the phase of the bus-path code.
set_property(SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_core0.c" "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_core1.c"
    "${CMAKE_CURRENT_LIST_DIR}/src/model/ls4_cia.c" APPEND PROPERTY COMPILE_OPTIONS -falign-functions=32)
set_property(SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_core0.c" APPEND PROPERTY COMPILE_OPTIONS
    -Wall -Wextra -Werror -Wshadow -Wdouble-promotion -Wundef -Wconversion -Wsign-conversion)
set_property(SOURCE "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_core1.c" "${CMAKE_CURRENT_LIST_DIR}/src/lockstep/ls_adj.c"
    APPEND PROPERTY COMPILE_OPTIONS -Wall -Wextra -Werror -Wshadow -Wdouble-promotion -Wundef -Wconversion -Wsign-conversion)
# The console: the release has none (no USB, no stdio); LS_CONSOLE 1 or 2 keeps USB (above).
pico_enable_stdio_usb(picocia_ls ${LS_STDIO_USB})
pico_enable_stdio_uart(picocia_ls ${LS_STDIO_USB})
target_link_libraries(picocia_ls PRIVATE trl_firmware_options)
pico_set_binary_type(picocia_ls copy_to_ram)
# Dead code, diagnostics or long comments stop the build here, before the UF2 is made.  There is no switch.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET picocia_ls POST_BUILD VERBATIM
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/check_image.py" --src "${CMAKE_CURRENT_LIST_DIR}/src"
            --include "${CMAKE_CURRENT_LIST_DIR}/include" --map "$<TARGET_FILE:picocia_ls>.map"
            --elf "$<TARGET_FILE:picocia_ls>" --nm "${CMAKE_NM}" --console ${LS_CONSOLE})
pico_add_extra_outputs(picocia_ls)
pico_set_linker_script(picocia_ls "${CMAKE_CURRENT_LIST_DIR}/src/memmap.ld")
