// ===================================================================================
// Probe Functions (Test Pins, ADC and Timing) for Transistor Tester          * v1.0 *
// ===================================================================================
//
// Low-level access to the analog front-end of the tester. Each of the three test pins
// can be driven directly by an ADC pin (internal port resistance of about 20 Ohm),
// via a 680 Ohm resistor (RL) or via a 470 kOhm resistor (RH), to GND or to VCC.
//
// Functions available:
// --------------------
// PRB_init()               init ports, ADC and pull-up disable
// PRB_supply()             measure VCC (via 2.5V reference) and bandgap voltage
// PRB_portResistance()     measure output resistance of the port pins (RiL, RiH)
// PRB_off()                switch all test pins off (input, no current)
// PRB_discharge()          discharge the device under test, returns 0 on failure
// PRB_read(p)              read voltage at test pin p in mV (32 samples)
// PRB_readHR(p)            read voltage at test pin p in 1/32 mV (32 samples)
// PRB_readFast(p)          read voltage at test pin p in mV (4 samples)
// PRB_chargeTime(p,r,t,o,d) time until test pin p rises above bandgap (comparator)
// PRB_muldiv(a,b,c)        a * b / c with 64-bit intermediate result, rounded
// PRB_ln(a,b)              65536 * ln(a/b) for a >= b
//
// Test pin masks (p = 0..2 for TP1..TP3):
// ---------------------------------------
// TP_MSK(p)                direct ADC pin on T_PORT/T_DDR
// RL_MSK(p)                680R resistor pin on R_PORT/R_DDR
// RH_MSK(p)                470k resistor pin on R_PORT/R_DDR
//
// Notes:
// ------
// - The pull-ups are disabled globally (PUD), so a port bit can be set while the
//   pin is still an input. Switching on is done by writing PORT first, then DDR.
// - Voltages below 1V are measured with the internal bandgap as ADC reference for a
//   better resolution. The bandgap voltage is calibrated against VCC each test run.
//
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "system.h"
#include "gpio.h"
#include "../config.h"

// Port registers of the test circuit
#define R_DDR         DDRB        // resistor port (RL and RH)
#define R_PORT        PORTB
#define T_DDR         DDRC        // test port (direct ADC pins)
#define T_PORT        PORTC
#define T_PIN         PINC

// Masks of the test pins (p = 0..2)
#define TP_MSK(p)     (1 << (p))
#define RL_MSK(p)     (1 << ((p) << 1))
#define RH_MSK(p)     (2 << ((p) << 1))
#define TP_ALL        0x07        // all direct test pins
#define RL_ALL        0x15        // all RL resistors
#define RH_ALL        0x2a        // all RH resistors

// Test pin designators
enum { TP1, TP2, TP3 };

// Measurement conditions (updated each test run)
extern uint16_t PRB_vcc;          // supply voltage in mV
extern uint16_t PRB_vbg;          // bandgap voltage in mV
extern uint16_t PRB_riL;          // output resistance of a port pin to GND in 0.1 Ohm
extern uint16_t PRB_riH;          // output resistance of a port pin to VCC in 0.1 Ohm

#define PRB_RLL       ((uint32_t)RL_VALUE + PRB_riL) // RL to GND incl. port (0.1 Ohm)
#define PRB_RLH       ((uint32_t)RL_VALUE + PRB_riH) // RL to VCC incl. port (0.1 Ohm)

// Probe functions
void     PRB_init(void);          // init ports and ADC
void     PRB_supply(void);        // measure VCC and bandgap
void     PRB_portResistance(void);// measure port resistance
void     PRB_off(void);           // all test pins off
uint8_t  PRB_discharge(void);     // discharge DUT, 0: failed
uint32_t PRB_readHR(uint8_t p);   // read voltage in 1/32 mV
uint16_t PRB_read(uint8_t p);     // read voltage in mV
uint16_t PRB_readFast(uint8_t p); // read voltage in mV, only 4 samples
uint32_t PRB_chargeTime(uint8_t p, uint8_t rport, uint8_t tport, uint16_t maxovf, uint8_t delay);
uint32_t PRB_muldiv(uint32_t a, uint32_t b, uint32_t c);
uint32_t PRB_ln(uint32_t a, uint32_t b);

// Wait and read helpers
#define PRB_read5ms(p)    ({ DLY_ms(5);  PRB_read(p); })
#define PRB_read10ms(p)   ({ DLY_ms(10); PRB_read(p); })
#define PRB_diff(a, b)    ((a) > (b) ? (a) - (b) : (b) - (a))

#ifdef __cplusplus
}
#endif
