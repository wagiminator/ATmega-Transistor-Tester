// ===================================================================================
// Display Functions for Transistor Tester                                    * v1.0 *
// ===================================================================================
//
// Functions available:
// --------------------
// DSP_init()               init OLED
// DSP_screen(title)        clear screen and draw the title bar
// DSP_line(y, str)         print flash string in line y (0..7)
// DSP_big(y, str)          print flash string centered in big font at line y
// DSP_splash()             start screen
// DSP_testing()            screen during the test
// DSP_result()             show the test result (from TT)
// DSP_calibration()        show the calibration values
//
// Notes:
// ------
// - Strings are kept in flash, use the macro FS("text").
// - "\x01" prints the Ohm sign, "\x02" the micro sign.
//
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "tester.h"

// String in flash memory
#define FS(s)         (__extension__({static const __flash char __c[] = (s); &__c[0];}))
#define S_OHM         "\x01"      // Ohm sign
#define S_MU          "\x02"      // micro sign

void DSP_init(void);
void DSP_screen(const __flash char* title);
void DSP_line(uint8_t y, const __flash char* str);
void DSP_big(uint8_t y, const __flash char* str);
void DSP_splash(void);
void DSP_testing(void);
void DSP_result(void);
void DSP_calibration(void);

#ifdef __cplusplus
}
#endif
