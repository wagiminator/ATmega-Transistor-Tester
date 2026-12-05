// ===================================================================================
// Part Detection and Measurement Functions for Transistor Tester             * v1.0 *
// ===================================================================================
//
// Functions available:
// --------------------
// TT_clear()               clear all results
// TT_checkPins(hi,lo,tri)  check one pin combination for semiconductors, diodes and
//                          resistors (called for all 6 permutations)
// TT_capacitance(hi,lo)    measure capacitance between hi and lo, keep the biggest
// TT_partCap(hi,lo)        measure capacitance of a diode or gate into TT.cap
// TT_capRaw(hi,lo)         charge time with RH in pF (without zero offset)
// TT_esr(hi,lo)            measure ESR or small resistance in 0.01 Ohm
// TT_vloss()               measure voltage loss of the found capacitor
// TT_inductance()          measure inductance of the found resistor
// TT_reverseCurrent(k,a)   measure reverse current of a diode in nA
// TT_gateThreshold()       measure gate threshold of the found E-MOSFET/IGBT
// TT_shorted()             check if all three test pins are shorted
//
// Notes:
// ------
// - All results are stored in the global structure TT.
// - Units: voltages in mV, currents in uA (Ir in nA), resistance in 0.1 Ohm,
//   ESR in 0.01 Ohm, capacitance and inductance as value and power of ten.
//
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "probe.h"

// Part types (order is important: higher types are not overwritten by lower ones)
enum { PART_NONE, PART_RESISTOR, PART_DIODE, PART_TRANSISTOR, PART_FET, PART_THYRISTOR,
       PART_TRIAC, PART_CAPACITOR, PART_CELL };

// Mode bits of transistors and FETs
#define MODE_P        0x01        // P type (PNP, P-channel), else N type
#define MODE_D        0x02        // depletion mode FET, else enhancement mode
#define MODE_MOS      0x04        // MOSFET
#define MODE_JFET     0x08        // JFET
#define MODE_IGBT     0x10        // IGBT

// Transistor data (N or P type)
typedef struct {
  uint8_t  count;                 // number of detections
  uint8_t  b, c, e;               // base/gate, collector/drain, emitter/source pins
  uint16_t hfe;                   // current gain (BJT)
  uint16_t ube;                   // base-emitter voltage, gate voltage (mV)
  uint16_t ic;                    // collector/drain current (uA)
} TT_trans_t;

// Diode data
typedef struct {
  uint8_t  a, k;                  // anode and cathode pin
  uint16_t uf;                    // forward voltage (mV)
} TT_diode_t;

// Value with power of ten (e.g. capacitance 4700 * 10^-12 F)
typedef struct {
  uint32_t v;                     // value
  int8_t   e;                     // exponent
} TT_val_t;

// All results of a test run
typedef struct {
  uint8_t    part;                // part type
  uint8_t    mode;                // mode bits
  TT_trans_t n, p;                // N and P type transistor data
  uint8_t    ndiodes;             // number of diodes found
  TT_diode_t diode[6];            // diode data
  uint8_t    nres;                // number of resistors found
  uint8_t    reslist[3];          // pin pair numbers of the found resistors
  uint8_t    reschk[3];           // resistor check state per pin pair
  uint32_t   resval[3];           // resistance per pin pair (0.1 Ohm)
  TT_val_t   cap;                 // capacitance (F)
  uint8_t    ca, cb;              // capacitor pins (low, high)
  uint16_t   vloss;               // voltage loss of capacitor (0.1%), 0: unknown
  uint16_t   esr;                 // ESR or small resistance (0.01 Ohm), 0xffff: unknown
  TT_val_t   ind;                 // inductance (H)
  uint16_t   ir;                  // reverse current of a diode (nA)
  uint16_t   vth;                 // gate threshold voltage (mV)
} TT_t;

extern TT_t TT;

// Pin pair number of two test pins (0: TP1-TP2, 1: TP1-TP3, 2: TP2-TP3)
#define TT_pair(a, b)       ((a) + (b) - 1)

// Functions
void     TT_clear(void);
void     TT_checkPins(uint8_t hi, uint8_t lo, uint8_t tri);
void     TT_capacitance(uint8_t hi, uint8_t lo);
uint16_t TT_esr(uint8_t hi, uint8_t lo);
void     TT_vloss(void);
void     TT_inductance(void);
uint16_t TT_reverseCurrent(uint8_t k, uint8_t a);
void     TT_gateThreshold(void);
uint8_t  TT_shorted(void);
uint32_t TT_capRaw(uint8_t hi, uint8_t lo);
void     TT_partCap(uint8_t hi, uint8_t lo);

#ifdef __cplusplus
}
#endif
