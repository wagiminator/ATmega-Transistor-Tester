// ===================================================================================
// Project:   Transistor Tester - Universal Component Tester with ATmega328P
// Version:   v1.0
// Year:      2026
// Author:    Stefan Wagner
// Github:    https://github.com/wagiminator
// EasyEDA:   https://easyeda.com/wagiminator
// License:   http://creativecommons.org/licenses/by-sa/3.0/
// ===================================================================================
//
// Description:
// ------------
// The Transistor Tester identifies and measures components connected to its three
// test pins in any order: NPN and PNP transistors, N- and P-channel MOSFETs
// (enhancement and depletion), JFETs, IGBTs, thyristors, triacs, diodes, resistors,
// capacitors and inductors. The results are shown with a symbol and the pin
// assignment on an SSD1306 OLED.
//
// Each test pin is connected directly to an ADC pin and via 680 Ohm and 470 kOhm to
// two further port pins. By switching these resistors to VCC or GND and measuring the
// voltages, the firmware finds out how the part behaves. A 2.5V precision reference
// is used to measure the supply voltage, the internal bandgap is calibrated against
// it in each test run.
//
// This firmware is a complete rewrite based on the measurement principles of the AVR
// Transistortester by Markus Frejek and Karl-Heinz Kuebbeler:
// https://www.mikrocontroller.net/articles/AVR_Transistortester
//
// Operating Instructions:
// -----------------------
// - Connect the tester to a 5V USB power supply.
// - Discharge capacitors before connecting them!
// - Insert the part into the test socket (pins 1, 2, 3 in any order).
// - Press TEST. The result is shown until TEST is pressed again.
// - Self-test and calibration: short all three test pins and press TEST. Confirm with
//   TEST within 5 seconds, remove the short when asked and wait for the results.
//
// Compilation Instructions:
// -------------------------
// - Adjust the settings in config.h if necessary.
// - Make sure GCC toolchain (gcc-avr, avr-libc) and avrdude are installed.
// - Connect an ISP programmer (e.g. USBasp) to the ICSP header of the tester.
// - Run 'make fuses' once, then 'make flash'.


// ===================================================================================
// Libraries, Definitions and Macros
// ===================================================================================
#include "system.h"             // for system functions
#include "gpio.h"               // for GPIO functions
#include "probe.h"              // for the test pins
#include "tester.h"             // for part detection and measurement
#include "calib.h"              // for calibration
#include "display.h"            // for the OLED screens
#include "../config.h"          // user configuration

// ===================================================================================
// Key Functions
// ===================================================================================
#define KEY_pressed()   (!PIN_read(PIN_KEY))

// Wait for a key press (debounced) and release; returns 0 on timeout (0: no timeout)
static uint8_t KEY_wait(uint16_t timeout_ms) {
  uint16_t t = 0;
  while(KEY_pressed()) DLY_ms(10);              // wait for release first
  while(1) {
    if(KEY_pressed()) {
      DLY_ms(20);
      if(KEY_pressed()) break;
    }
    DLY_ms(10);
    if(timeout_ms && ((t += 10) >= timeout_ms)) return 0;
  }
  while(KEY_pressed()) DLY_ms(10);              // wait for release
  return 1;
}

// ===================================================================================
// Self-Test and Calibration
// ===================================================================================
static void selftest(void) {
  uint16_t t;
  DSP_screen(FS("Selftest"));
  DSP_line(2, FS("Test pins shorted."));
  DSP_line(4, FS("Press TEST to start"));
  DSP_line(5, FS("the selftest."));
  if(!KEY_wait(5000)) return;

  DSP_screen(FS("Selftest"));
  DSP_line(2, FS("Zero resistance..."));
  TT_clear();
  CAL_zeroESR();

  DSP_line(4, FS("Remove the short!"));
  for(t = 600; t; t--) {                        // wait up to 60s for open pins
    if(!TT_shorted()) break;
    DLY_ms(100);
  }
  if(!t) return;
  DLY_ms(1000);
  DSP_line(5, FS("Zero capacitance..."));
  CAL_zeroCap();
  CAL_save();

  DSP_calibration();
  KEY_wait(0);
}

// ===================================================================================
// Test Run
// ===================================================================================
static void measure(void) {
  TT_clear();
  PRB_supply();                                 // supply and bandgap voltage
  if(!PRB_discharge()) {                        // voltage at the test pins
    TT.part = PART_CELL;
    return;
  }
  PRB_portResistance();                         // output resistance of the ports

  // Check all six pin combinations (hi, lo, tri)
  TT_checkPins(TP1, TP2, TP3);
  TT_checkPins(TP2, TP1, TP3);
  TT_checkPins(TP1, TP3, TP2);
  TT_checkPins(TP3, TP1, TP2);
  TT_checkPins(TP2, TP3, TP1);
  TT_checkPins(TP3, TP2, TP1);

  // Nothing found: look for a capacitor
  if(TT.part == PART_NONE) {
    TT_capacitance(TP3, TP1);
    TT_capacitance(TP3, TP2);
    TT_capacitance(TP2, TP1);
  }

  // Additional measurements
  switch(TT.part) {
    case PART_DIODE:
      if(TT.ndiodes == 1) {
        TT_partCap(TT.diode[0].k, TT.diode[0].a); // junction capacitance (reverse)
        TT.ir = TT_reverseCurrent(TT.diode[0].k, TT.diode[0].a);
      }
      break;
    case PART_FET:
      if(!(TT.mode & (MODE_D | MODE_JFET))) {
        TT_trans_t* t = (TT.mode & MODE_P) ? &TT.p : &TT.n;
        TT_gateThreshold();
        TT_partCap(t->b, t->e);                 // gate capacitance
      }
      break;
    case PART_RESISTOR:
      if(TT.nres == 1) {
        uint8_t pair = TT.reslist[0];
        uint8_t a = (pair == 2) ? TP2 : TP1;
        uint8_t b = (pair == 0) ? TP2 : TP3;
        TT_inductance();
        if(!TT.ind.v && (TT.resval[pair] < 100))  // < 10 Ohm: 0.01 Ohm resolution
          TT.esr = TT_esr(b, a);
      }
      break;
    case PART_CAPACITOR: {
      uint32_t cnf = (TT.cap.e == -12) ? TT.cap.v / 1000 : TT.cap.v;
      if(cnf >= 90) TT.esr = TT_esr(TT.cb, TT.ca); // ESR from 90nF
      TT_vloss();
      break;
    }
    default:
      break;
  }
  PRB_discharge();
  PRB_off();
}

// ===================================================================================
// Main Function
// ===================================================================================
int main(void) {
  // Setup
  CLK_init();                                   // set system clock
  PIN_input(PIN_KEY);                           // TEST button (external pull-up)
  PRB_init();                                   // test pins and ADC
  CAL_load();                                   // calibration values
  DSP_init();                                   // OLED
  PRB_supply();                                 // supply voltage for the start screen
  DSP_splash();

  // Loop
  while(1) {
    KEY_wait(0);                                // wait for TEST
    DSP_testing();
    PRB_supply();
    if(PRB_discharge() && TT_shorted()) {       // all test pins shorted: self-test
      selftest();
      DSP_splash();
      continue;
    }
    measure();
    DSP_result();
  }
}
