/*
 * PicoCIA: pico-sdk board header for the PicoCIA HW 1.1 board (RP2354B, the RP2350B with 2 MB of flash in the package, UART0 on GPIO0 / 1).
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord)
 * Derived from the pico-sdk 2.2.0 board headers (BSD-3-Clause, Raspberry Pi
 * (Trading) Ltd).
 * No PICO_DEFAULT_LED_PIN: GPIO25 is D4, and the LED on GPIO40 is the firmware's BUSY line.
 */
/* -----------------------------------------------------
 * NOTE: THIS HEADER IS ALSO INCLUDED BY ASSEMBLER SO
 *       SHOULD ONLY CONSIST OF PREPROCESSOR DIRECTIVES
 * ----------------------------------------------------- */
#ifndef _BOARDS_PICOCIA_HW_1_1_H
#define _BOARDS_PICOCIA_HW_1_1_H

/* clang-format is off for the body: it mis-indents the lines after the bare
 * pico_board_cmake_set(_default) calls (a pico-sdk board-header idiom, not C
 * statements). */
// clang-format off

pico_board_cmake_set(PICO_PLATFORM, rp2350)
#define PICO_RP2350A 0            /* RP2350B die, RP2354B package: 48 GPIO */

#ifndef PICO_DEFAULT_UART
#define PICO_DEFAULT_UART 0
#endif
#ifndef PICO_DEFAULT_UART_TX_PIN
#define PICO_DEFAULT_UART_TX_PIN 0
#endif
#ifndef PICO_DEFAULT_UART_RX_PIN
#define PICO_DEFAULT_UART_RX_PIN 1
#endif

/* No PICO_DEFAULT_LED_PIN on purpose. */

#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif
pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (2 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#endif

/* The SDK's own default. The board's chips are A4. */
pico_board_cmake_set_default(PICO_RP2350_A2_SUPPORTED, 1)
#ifndef PICO_RP2350_A2_SUPPORTED
#define PICO_RP2350_A2_SUPPORTED 1
#endif

// clang-format on

#endif
