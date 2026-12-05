// ===================================================================================
// Project:   Transistor Tester - Configuration
// Version:   v1.0
// Year:      2026
// Author:    Stefan Wagner
// Github:    https://github.com/wagiminator
// EasyEDA:   https://easyeda.com/wagiminator
// License:   http://creativecommons.org/licenses/by-sa/3.0/
// ===================================================================================
//
// All settings of the firmware are collected here. The pin assignment follows the
// schematic in the hardware folder (TransistorTester_schematic.pdf).

#pragma once

// ===================================================================================
// Pin Assignment
// ===================================================================================
// Test pins: the three ADC pins are connected directly to the test port. Each test pin
// has a 680 Ohm (RL) and a 470 kOhm (RH) resistor to a pin of PORTB. The firmware
// switches whole port registers at once, so the order below is mandatory (checked
// at compile time in probe.c).
#define PIN_TP1         PC0       // test pin 1, ADC0
#define PIN_TP2         PC1       // test pin 2, ADC1
#define PIN_TP3         PC2       // test pin 3, ADC2
#define PIN_RL1         PB0       // 680R (R4) to test pin 1
#define PIN_RH1         PB1       // 470k (R5) to test pin 1
#define PIN_RL2         PB2       // 680R (R6) to test pin 2
#define PIN_RH2         PB3       // 470k (R7) to test pin 2
#define PIN_RL3         PB4       // 680R (R8) to test pin 3
#define PIN_RH3         PB5       // 470k (R9) to test pin 3

#define PIN_REF         PC4       // 2.5V precision reference LM4040 (ADC4)
#define PIN_KEY         PD7       // TEST button (low when pressed, 27k pull-up)
#define PIN_SDA         PD2       // OLED I2C serial data (software I2C)
#define PIN_SCL         PD5       // OLED I2C serial clock (software I2C)
#define I2C_CLKRATE     400000    // OLED I2C clock rate in Hz

// ===================================================================================
// Analog Front-End
// ===================================================================================
#define RL_VALUE        6800      // low test resistors R4, R6, R8 in 0.1 Ohm (680 Ohm)
#define RH_VALUE        470000    // high test resistors R5, R7, R9 in Ohm (470 kOhm)
#define REF_VOLTAGE     2500      // voltage of the precision reference U2 in mV

// ===================================================================================
// Corrections and Calibration Defaults
// ===================================================================================
// The defaults are used until the self-test with shorted test pins has stored
// calibration values in the EEPROM.
#define CAP_ZERO        38        // default zero offset of capacitance in pF
#define ESR_ZERO        20        // default zero offset of ESR in 0.01 Ohm
#define CAP_COMP_OFFSET 0         // comparator offset to bandgap voltage in mV
#define IND_ZERO_TICKS  6         // timer ticks between switching and capture (L meas.)
