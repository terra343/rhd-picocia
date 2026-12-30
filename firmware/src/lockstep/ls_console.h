/* PicoCIA: the USB console's build switches.
 * Copyright (c) 2026, the PicoCIA contributors (Retro Hardware Discord) */
#ifndef LS_CONSOLE_H
#define LS_CONSOLE_H

#ifndef LS_USB_CONSOLE
#define LS_USB_CONSOLE 0
#endif
#ifndef LS_USB_RESET
#define LS_USB_RESET 0
#endif
#if LS_USB_CONSOLE
#include <stdio.h>
#endif

/* Code that only the console needs. */
#if LS_USB_CONSOLE
#define LS_CON(...) __VA_ARGS__
#else
#define LS_CON(...)
#endif

#endif
