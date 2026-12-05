// ===================================================================================
// Calibration Functions for Transistor Tester                                * v1.0 *
// ===================================================================================
//
// Functions available:
// --------------------
// CAL_load()               load calibration values from EEPROM (or defaults)
// CAL_zeroESR()            measure zero ESR with shorted test pins
// CAL_zeroCap()            measure zero capacitance with open test pins
// CAL_save()               save calibration values to EEPROM
//
// Calibration values:
// -------------------
// CAL_c0[pair]             zero offset of capacitance in pF
// CAL_esr0[pair]           zero offset of ESR (resistance of the test leads) in 0.01 Ohm
// CAL_valid                1 if values from the self-test are in use
//
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "tester.h"

extern uint8_t CAL_c0[3];         // zero capacitance per pin pair (pF)
extern uint8_t CAL_esr0[3];       // zero ESR per pin pair (0.01 Ohm)
extern uint8_t CAL_valid;         // 1: calibrated by self-test

void CAL_load(void);              // load values from EEPROM
void CAL_zeroESR(void);           // measure zero ESR (pins shorted)
void CAL_zeroCap(void);           // measure zero capacitance (pins open)
void CAL_save(void);              // save values to EEPROM

#ifdef __cplusplus
}
#endif
