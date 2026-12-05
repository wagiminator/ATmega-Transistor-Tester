// ===================================================================================
// Basic GPIO, ADC and CMP Functions for ATmega48/88/168/328(P)               * v1.0 *
// ===================================================================================
//
// Pins must be defined as PB0, PB1, .., PD7 - e.g.:
// #define PIN_LED PB5      // LED on pin PB5
//
// PIN functions available:
// ------------------------
// PIN_input(PIN)           set PIN as INPUT (*)
// PIN_output(PIN)          set PIN as OUTPUT
// PIN_pullup(PIN)          enable internal PULLUP resistor on PIN (PIN must be INPUT)
// PIN_pulloff(PIN)         disable internal PULLUP resistor on PIN (*)
//
// PIN_low(PIN)             set PIN output value to LOW (*)
// PIN_high(PIN)            set PIN output value to HIGH
// PIN_toggle(PIN)          toggle PIN output value
// PIN_read(PIN)            read PIN input value
// PIN_write(PIN, val)      write PIN output value (0 = LOW / 1 = HIGH)
//
// PIN_enable(PIN)          enable digital input buffer of ADC pin (PC0..PC5) (*)
// PIN_disable(PIN)         disable digital input buffer of ADC pin (PC0..PC5)
// PIN_INT_enable(PIN)      enable pin change interrupt on PIN
// PIN_INT_disable(PIN)     disable pin change interrupt on PIN (*)
//
// PORT functions available:
// -------------------------
// PORTB_input()            set complete PORT as input
// PORTB_output()           set complete PORT as output
// PORTB_low()              set complete PORT output value to LOW
// PORTB_high()             set complete PORT output value to HIGH
// PORTB_write(val)         write PORT output value
// PORTB_toggle()           toggle PORT output value
// PORTB_read()             read PORT input value
// PORTB_dir(val)           write PORT direction register (1 = output)
//
// PORTC_...() and PORTD_...() accordingly.
//
// ADC functions available:
// ------------------------
// ADC_init()               init and enable ADC, 10-bit, single-shot, AVCC as reference
// ADC_enable()             enable analog-to-digital converter (ADC)
// ADC_disable()            disable ADC
// ADC_input(PIN)           select PIN as ADC input (PC0..PC5)
// ADC_input_VREF()         set internal 1.1V bandgap reference as ADC input
// ADC_input_TEMP()         set internal temperature sensor as ADC input
// ADC_input_GND()          set ground as ADC input
// ADC_input_channel(n)     set ADC channel n as input (0..7, 8: TEMP, 14: VREF, 15: GND)
// ADC_REF_AVCC()           select AVCC as ADC reference (*)
// ADC_REF_1V1()            select internal 1.1V bandgap as ADC reference
// ADC_REF_EXT()            select external reference on pin AREF as ADC reference
// ADC_start()              start ADC conversion
// ADC_isRunning()          check if ADC conversion is running
// ADC_read()               sample and read 10-bit ADC value
// ADC_read_VDD()           sample and read VDD in mV (using nominal 1.1V bandgap)
//
// CMP (analog comparator) functions available:
// --------------------------------------------
// CMP_enable()             enable comparator (*)
// CMP_disable()            disable comparator
// CMP_POS_AIN0()           set AIN0 (PD6) as non-inverting input (*)
// CMP_POS_VREF()           set internal 1.1V bandgap as non-inverting input
// CMP_NEG_AIN1()           set AIN1 (PD7) as inverting input (*)
// CMP_NEG_ADC(PIN)         set ADC pin (PC0..PC5) as inverting input (ADC must be disabled)
// CMP_ICP_enable()         connect comparator output to input capture of TIMER1
// CMP_ICP_disable()        disconnect comparator from TIMER1 (*)
// CMP_read()               read comparator output (1: pos > neg)
// CMP_FLAG_read()          read CMP interrupt flag
// CMP_FLAG_clear()         clear CMP interrupt flag
//
// Notes:
// ------
// - (*) reset state
// - Pins used for ADC and CMP should be set with PIN_input and PIN_disable beforehand.
// - ADC input pins: PC0..PC5 (ADC0..ADC5), ADC6/ADC7 only on 32-pin packages.
// - With constant pin names the macros compile to single sbi/cbi/sbis instructions.
// - PIN_pullup() and PIN_high() set the same bit: on an input it switches the pull-up
//   on, on an output it drives the pin high.
// - PB6/PB7 are used by the crystal (if selected by fuses), PC6 is RESET.
// - The tolerance of the internal bandgap is +/-10%, so ADC_read_VDD() is only a
//   rough estimate.
//
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "system.h"

// ===================================================================================
// Enumerate PIN Designators (use these designators to define pins)
// ===================================================================================
// avr-libc defines PB0..PD7 as bit numbers (0..7); they are replaced by pin numbers
#undef PB0
#undef PB1
#undef PB2
#undef PB3
#undef PB4
#undef PB5
#undef PB6
#undef PB7
#undef PC0
#undef PC1
#undef PC2
#undef PC3
#undef PC4
#undef PC5
#undef PC6
#undef PD0
#undef PD1
#undef PD2
#undef PD3
#undef PD4
#undef PD5
#undef PD6
#undef PC7
#undef PD7

enum { PB0, PB1, PB2, PB3, PB4, PB5, PB6, PB7,
       PC0, PC1, PC2, PC3, PC4, PC5, PC6, PC7,
       PD0, PD1, PD2, PD3, PD4, PD5, PD6, PD7 };

// Port registers: PINx, DDRx and PORTx follow each other for B, C and D
#define _GPIO_PIN(x)        (&PINB )[((x)>>3)*3]
#define _GPIO_DDR(x)        (&DDRB )[((x)>>3)*3]
#define _GPIO_PORT(x)       (&PORTB)[((x)>>3)*3]
#define _GPIO_MSK(x)        (1<<((x)&7))

// ===================================================================================
// PIN Functions
// ===================================================================================
#define PIN_input(x)        _GPIO_DDR(x)  &= ~_GPIO_MSK(x)
#define PIN_output(x)       _GPIO_DDR(x)  |=  _GPIO_MSK(x)
#define PIN_pullup(x)       _GPIO_PORT(x) |=  _GPIO_MSK(x)
#define PIN_pulloff(x)      _GPIO_PORT(x) &= ~_GPIO_MSK(x)

#define PIN_low(x)          _GPIO_PORT(x) &= ~_GPIO_MSK(x)
#define PIN_high(x)         _GPIO_PORT(x) |=  _GPIO_MSK(x)
#define PIN_toggle(x)       _GPIO_PIN(x)   =  _GPIO_MSK(x)
#define PIN_read(x)         (_GPIO_PIN(x) &   _GPIO_MSK(x))
#define PIN_write(x, v)     ((v) ? (PIN_high(x)) : (PIN_low(x)))

#define PIN_enable(x)       DIDR0 &= ~_GPIO_MSK(x)
#define PIN_disable(x)      DIDR0 |=  _GPIO_MSK(x)

#define PIN_INT_enable(x)   do { (&PCMSK0)[(x)>>3] |= _GPIO_MSK(x);         \
                                 PCICR |= 1<<((x)>>3); } while(0)
#define PIN_INT_disable(x)  (&PCMSK0)[(x)>>3] &= ~_GPIO_MSK(x)

// ===================================================================================
// PORT Functions
// ===================================================================================
#define PORTB_input()       DDRB  = 0x00
#define PORTB_output()      DDRB  = 0xff
#define PORTB_low()         PORTB = 0x00
#define PORTB_high()        PORTB = 0xff
#define PORTB_write(v)      PORTB = (v)
#define PORTB_toggle()      PINB  = 0xff
#define PORTB_read()        (PINB)
#define PORTB_dir(v)        DDRB  = (v)

#define PORTC_input()       DDRC  = 0x00
#define PORTC_output()      DDRC  = 0x7f
#define PORTC_low()         PORTC = 0x00
#define PORTC_high()        PORTC = 0x7f
#define PORTC_write(v)      PORTC = (v)
#define PORTC_toggle()      PINC  = 0x7f
#define PORTC_read()        (PINC)
#define PORTC_dir(v)        DDRC  = (v)

#define PORTD_input()       DDRD  = 0x00
#define PORTD_output()      DDRD  = 0xff
#define PORTD_low()         PORTD = 0x00
#define PORTD_high()        PORTD = 0xff
#define PORTD_write(v)      PORTD = (v)
#define PORTD_toggle()      PIND  = 0xff
#define PORTD_read()        (PIND)
#define PORTD_dir(v)        DDRD  = (v)

// ===================================================================================
// ADC Functions
// ===================================================================================

// Define ADC prescaler according to F_CPU for 50kHz <= CLK_ADC <= 200kHz
#if   F_CPU > 12800000
  #define ADC_PRESC         7         // divide by 128
#elif F_CPU >  6400000
  #define ADC_PRESC         6         // divide by 64
#elif F_CPU >  3200000
  #define ADC_PRESC         5         // divide by 32
#elif F_CPU >  1600000
  #define ADC_PRESC         4         // divide by 16
#else
  #define ADC_PRESC         3         // divide by 8
#endif

#define ADC_enable()        ADCSRA  =  (1<<ADEN) | (1<<ADIF) | ADC_PRESC
#define ADC_disable()       ADCSRA  =  (1<<ADIF) | ADC_PRESC
#define ADC_start()         ADCSRA |=  (1<<ADSC)
#define ADC_isRunning()     (ADCSRA &  (1<<ADSC))

#define ADC_input_channel(n) ADMUX  =  (ADMUX & 0xf0) | ((n) & 0x0f)
#define ADC_input(PIN)      ADC_input_channel((PIN) - PC0)
#define ADC_input_TEMP()    ADC_input_channel(8)
#define ADC_input_VREF()    ADC_input_channel(14)
#define ADC_input_GND()     ADC_input_channel(15)

#define ADC_REF_EXT()       ADMUX  &= ~((1<<REFS1) | (1<<REFS0))
#define ADC_REF_AVCC()      ADMUX   =  (ADMUX & ~(1<<REFS1)) | (1<<REFS0)
#define ADC_REF_1V1()       ADMUX  |=  (1<<REFS1) | (1<<REFS0)

// ADC init
static inline void ADC_init(void) {
  ADMUX  = (1<<REFS0);                        // AVCC as reference, right adjusted
  ADCSRA = (1<<ADEN) | (1<<ADIF) | ADC_PRESC; // enable ADC, single shot, set prescaler
}

// ADC read (10-bit, single shot)
static inline uint16_t ADC_read(void) {
  ADCSRA |= (1<<ADSC);                        // start sampling
  while(ADCSRA & (1<<ADSC));                  // wait until sampling complete
  return ADC;                                 // return sample value
}

// Sample and read supply voltage (VDD) in millivolts (mV)
static inline uint16_t ADC_read_VDD(void) {
  uint8_t admux = ADMUX;                      // save ADC settings
  ADMUX = (1<<REFS0) | 14;                    // AVCC as reference, bandgap as input
  DLY_us(250);                                // give time to settle
  ADC_read();                                 // dummy read
  uint16_t raw = ADC_read();                  // sample bandgap
  ADMUX = admux;                              // restore ADC settings
  if(!raw) return 0xffff;                     // prevent division by zero
  return((1100UL * 1024) / raw);              // calculate and return VDD in mV
}

// ===================================================================================
// CMP Functions (Analog Comparator)
// ===================================================================================
#define CMP_enable()        ACSR   &= ~(1<<ACD)
#define CMP_disable()       ACSR   |=  (1<<ACD)
#define CMP_POS_AIN0()      ACSR   &= ~(1<<ACBG)
#define CMP_POS_VREF()      ACSR   |=  (1<<ACBG)
#define CMP_NEG_AIN1()      ADCSRB &= ~(1<<ACME)
#define CMP_NEG_ADC(PIN)    do { ADCSRB |= (1<<ACME); ADC_input(PIN); } while(0)
#define CMP_ICP_enable()    ACSR   |=  (1<<ACIC)
#define CMP_ICP_disable()   ACSR   &= ~(1<<ACIC)
#define CMP_read()          (ACSR  &   (1<<ACO))
#define CMP_FLAG_read()     (ACSR  &   (1<<ACI))
#define CMP_FLAG_clear()    ACSR   |=  (1<<ACI)

#ifdef __cplusplus
}
#endif
