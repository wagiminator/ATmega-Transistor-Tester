// ===================================================================================
// Basic System Functions for ATmega48/88/168/328(P)                          * v1.0 *
// ===================================================================================
//
// System clock functions available:
// ---------------------------------
// CLK_init()               init system clock prescaler according to F_CPU and CLK_SOURCE
//
// Watchdog Timer (WDT) functions available:
// -----------------------------------------
// WDT_start(ms)            start WDT with period in ms (16, 32, 64, ..., 8192)
// WDT_stop()               stop watchdog timer
// WDT_reset()              reset watchdog timer
// WDT_feed()               reset watchdog timer (alias)
//
// Delay (DLY) functions available:
// --------------------------------
// DLY_ticks(n)             delay n clock cycles
// DLY_cycles(n)            delay n clock cycles (alias)
// DLY_us(n)                delay n microseconds
// DLY_ms(n)                delay n milliseconds
//
// Sleep functions available:
// --------------------------
// SLEEP_set_IDLE()         set sleep mode to IDLE
// SLEEP_set_ADC()          set sleep mode to ADC NOISE REDUCTION
// SLEEP_set_PDOWN()        set sleep mode to POWER-DOWN
// SLEEP_now()              start sleep mode
//
// Reset (RST) functions available:
// --------------------------------
// RST_now()                conduct software reset (via watchdog)
// RST_clearFlags()         clear all reset flags
// RST_wasWDT()             check if last reset was caused by watchdog
// RST_wasExternal()        check if last reset was caused by external
// RST_wasBrownout()        check if last reset was caused by brown-out
// RST_wasPower()           check if last reset was caused by power-on
//
// Interrupt (INT) functions available:
// ------------------------------------
// INT_enable()             global interrupt enable
// INT_disable()            global interrupt disable
// INT_SREG_read()          read status register (SREG)
// INT_SREG_write(v)        write status register (SREG)
// INT_ATOMIC_BLOCK { }     execute block without being interrupted
//
// EEPROM functions available:
// ---------------------------
// EEPROM_read(a)             read  8-bit byte from EEPROM address a
// EEPROM_read_byte(a)        read  8-bit byte from EEPROM address a (alias)
// EEPROM_read_word(a)        read 16-bit word from EEPROM address a
// EEPROM_read_block(p,a,l)   read block of length l from EEPROM address a to pointer p
// EEPROM_write(a,b)          write (update)  8-bit byte b to EEPROM address a
// EEPROM_write_byte(a,b)     write (update)  8-bit byte b to EEPROM address a (alias)
// EEPROM_write_word(a,w)     write (update) 16-bit word w to EEPROM address a
// EEPROM_write_block(p,a,l)  write block of length l to EEPROM address a from pointer p
//
// Chip identification (ID) functions available:
// ---------------------------------------------
// ID_DEV_read()            read 24-bit device ID (signature, e.g. 0x1E950F for ATmega328P)
//
// Notes:
// ------
// - The clock source (internal RC, external crystal) is selected by the fuses.
//   CLK_init() only sets the system clock prescaler (CLKPR). The clock source must
//   match F_CPU (e.g. 8MHz crystal with lfuse 0xFF for F_CPU = 8000000).
// - F_CPU must be defined before system.h is included (e.g. in the makefile).
// - DLY_us() and DLY_ms() expect compile-time constants.
//
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// ===================================================================================
// System Clock (CLK) Functions
// ===================================================================================
#ifndef F_CPU
  #define F_CPU               1000000   // default (8MHz internal RC / 8 after reset)
#endif

#include <avr/io.h>
#include <avr/wdt.h>
#include <avr/sleep.h>
#include <avr/eeprom.h>
#include <avr/interrupt.h>
#include <avr/boot.h>
#include <util/delay.h>
#include <util/atomic.h>

// System clock prescaler (CLKPR) - the clock source frequency is set with CLK_SOURCE
#ifndef CLK_SOURCE
  #define CLK_SOURCE          F_CPU     // frequency of the clock source (crystal or RC)
#endif

#if   CLK_SOURCE == F_CPU
  #define CLK_PRESC_VAL       0x00      // no prescaler
#elif CLK_SOURCE == F_CPU * 2
  #define CLK_PRESC_VAL       0x01      // divide by 2
#elif CLK_SOURCE == F_CPU * 4
  #define CLK_PRESC_VAL       0x02      // divide by 4
#elif CLK_SOURCE == F_CPU * 8
  #define CLK_PRESC_VAL       0x03      // divide by 8
#elif CLK_SOURCE == F_CPU * 16
  #define CLK_PRESC_VAL       0x04      // divide by 16
#else
  #warning Unsupported system clock frequency, using fuse settings.
#endif

#ifdef CLK_PRESC_VAL
  #define CLK_init()          do { CLKPR = 1<<CLKPCE; CLKPR = CLK_PRESC_VAL; } while(0)
#else
  #define CLK_init()
#endif

// ===================================================================================
// Watchdog Timer (WDT) Functions
// ===================================================================================
#define WDT_start(ms)         wdt_enable( (ms) <=   16 ? WDTO_15MS  : (ms) <=   32 ? WDTO_30MS  : \
                                          (ms) <=   64 ? WDTO_60MS  : (ms) <=  128 ? WDTO_120MS : \
                                          (ms) <=  256 ? WDTO_250MS : (ms) <=  512 ? WDTO_500MS : \
                                          (ms) <= 1024 ? WDTO_1S    : (ms) <= 2048 ? WDTO_2S    : \
                                          (ms) <= 4096 ? WDTO_4S    : WDTO_8S )
#define WDT_stop()            wdt_disable()
#define WDT_reset()           wdt_reset()
#define WDT_feed()            wdt_reset()

// ===================================================================================
// Delay (DLY) Functions
// ===================================================================================
#define DLY_ticks(n)          __builtin_avr_delay_cycles(n)
#define DLY_cycles(n)         __builtin_avr_delay_cycles(n)
#define DLY_us(n)             _delay_us(n)
#define DLY_ms(n)             _delay_ms(n)

// ===================================================================================
// Sleep Functions
// ===================================================================================
#define SLEEP_set_IDLE()      SMCR = (0<<SM0) | (1<<SE)
#define SLEEP_set_ADC()       SMCR = (1<<SM0) | (1<<SE)
#define SLEEP_set_PDOWN()     SMCR = (2<<SM0) | (1<<SE)
#define SLEEP_now()           sleep_cpu()

// ===================================================================================
// Reset (RST) Functions
// ===================================================================================
#define RST_now()             do { wdt_enable(WDTO_15MS); while(1); } while(0)
#define RST_clearFlags()      MCUSR = 0
#define RST_wasWDT()          (MCUSR & (1<<WDRF))
#define RST_wasExternal()     (MCUSR & (1<<EXTRF))
#define RST_wasBrownout()     (MCUSR & (1<<BORF))
#define RST_wasPower()        (MCUSR & (1<<PORF))

// ===================================================================================
// Interrupt (INT) Functions
// ===================================================================================
#define INT_enable()          sei()
#define INT_disable()         cli()
#define INT_SREG_read()       (SREG)
#define INT_SREG_write(v)     SREG = (v)
#define INT_ATOMIC_BLOCK      ATOMIC_BLOCK(ATOMIC_RESTORESTATE)

// ===================================================================================
// EEPROM Functions
// ===================================================================================
#define EEPROM_read(a)            eeprom_read_byte((const uint8_t*)(a))
#define EEPROM_read_byte(a)       eeprom_read_byte((const uint8_t*)(a))
#define EEPROM_read_word(a)       eeprom_read_word((const uint16_t*)(a))
#define EEPROM_read_block(p,a,l)  eeprom_read_block((void*)(p), (const void*)(a), (l))
#define EEPROM_write(a,b)         eeprom_update_byte((uint8_t*)(a), (b))
#define EEPROM_write_byte(a,b)    eeprom_update_byte((uint8_t*)(a), (b))
#define EEPROM_write_word(a,w)    eeprom_update_word((uint16_t*)(a), (w))
#define EEPROM_write_block(p,a,l) eeprom_update_block((const void*)(p), (void*)(a), (l))

// ===================================================================================
// Chip Identification (ID) Functions
// ===================================================================================
#define ID_DEV_read()         (((uint32_t)boot_signature_byte_get(0) << 16) | \
                               ((uint16_t)boot_signature_byte_get(2) <<  8) | \
                                          boot_signature_byte_get(4))

#ifdef __cplusplus
}
#endif
