// ===================================================================================
// Probe Functions (Test Pins, ADC and Timing) for Transistor Tester          * v1.0 *
// ===================================================================================
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#include "probe.h"

// The firmware switches whole port registers, so the pin layout is fixed
_Static_assert(PIN_TP1 == PC0 && PIN_TP2 == PC1 && PIN_TP3 == PC2,
               "PIN_TP1..PIN_TP3 must be PC0..PC2 (ADC0..ADC2)");
_Static_assert(PIN_RL1 == PB0 && PIN_RH1 == PB1 && PIN_RL2 == PB2 &&
               PIN_RH2 == PB3 && PIN_RL3 == PB4 && PIN_RH3 == PB5,
               "PIN_RL1..PIN_RH3 must be PB0..PB5 in the order RL1,RH1,RL2,RH2,...");
_Static_assert(PIN_REF >= PC3 && PIN_REF <= PC5, "PIN_REF must be PC3..PC5 (ADC3..ADC5)");
_Static_assert(F_CPU == 8000000, "the timing of the measurements needs F_CPU = 8MHz");

// ===================================================================================
// Measurement Conditions
// ===================================================================================
uint16_t PRB_vcc = 5000;                        // supply voltage in mV
uint16_t PRB_vbg = 1100;                        // bandgap voltage in mV
uint16_t PRB_riL = 200;                         // port resistance to GND in 0.1 Ohm
uint16_t PRB_riH = 220;                         // port resistance to VCC in 0.1 Ohm

#define ADC_CH_VBG      14                      // ADC channel of the bandgap
#define ADC_REFS_AVCC   (1<<REFS0)              // ADMUX: AVCC as reference
#define ADC_REFS_VBG    ((1<<REFS1)|(1<<REFS0)) // ADMUX: bandgap as reference

// ===================================================================================
// Init and Basic Port Functions
// ===================================================================================

// Init ports and ADC
void PRB_init(void) {
  MCUCR |= (1<<PUD);                            // disable all pull-ups
  PRB_off();                                    // all test pins off
  ADC_init();                                   // ADC on, AVCC as reference
}

// Switch all test pins off (input, no current)
void PRB_off(void) {
  R_DDR  = 0;                                   // resistor pins to input
  R_PORT = 0;                                   // resistor pins to low
  T_DDR  = 0;                                   // test pins to input
  T_PORT = 0;                                   // test pins to low
}

// ===================================================================================
// ADC Functions
// ===================================================================================

// Sample 2^n conversions of ADC channel ch, return voltage in 1/32 mV
static uint32_t PRB_sample(uint8_t ch, uint8_t n) {
  uint16_t sum = 0;
  uint16_t ref = PRB_vcc;
  uint8_t  i;
  ADMUX = ADC_REFS_AVCC | ch;                   // AVCC reference, select channel
  ADC_read();                                   // dummy conversion after mux change
  for(i = 1 << n; i; i--) sum += ADC_read();    // sum up samples
  if(sum < (200U << n)) {                       // below 1V? -> better resolution
    ADMUX = ADC_REFS_VBG | ch;                  // bandgap as reference
    DLY_us(200);                                // settle reference (1nF at AREF)
    ADC_read();                                 // dummy conversion
    sum = 0;
    for(i = 1 << n; i; i--) sum += ADC_read();  // sum up samples
    ref = PRB_vbg;
  }
  return ((uint32_t)sum * ref) >> (n + 5);      // sum * ref / 1024 / 2^n * 32
}

// Read voltage at test pin p in 1/32 mV (32 samples)
uint32_t PRB_readHR(uint8_t p) {
  return PRB_sample(p, 5);
}

// Read voltage at test pin p in mV (32 samples)
uint16_t PRB_read(uint8_t p) {
  return (PRB_sample(p, 5) + 16) >> 5;
}

// Read voltage at test pin p in mV (4 samples, fast)
uint16_t PRB_readFast(uint8_t p) {
  return (PRB_sample(p, 2) + 16) >> 5;
}

// Measure VCC with the precision reference and calibrate the bandgap voltage
void PRB_supply(void) {
  uint16_t sum = 0;
  uint8_t  i;
  ADMUX = ADC_REFS_AVCC | (PIN_REF - PC0);      // reference voltage as input
  DLY_us(200);
  ADC_read();                                   // dummy conversion
  for(i = 64; i; i--) sum += ADC_read();        // 64 samples
  // VCC = Uref * 1024 / ADC; accept only plausible values (4.0V .. 5.6V)
  if((sum > (uint16_t)(64UL * 1024 * REF_VOLTAGE / 5600)) &&
     (sum < (uint16_t)(64UL * 1024 * REF_VOLTAGE / 4000)))
       PRB_vcc = (64UL * 1024 * REF_VOLTAGE + (sum >> 1)) / sum;
  else PRB_vcc = 5000;                          // no reference found: assume 5V
  ADMUX = ADC_REFS_AVCC | ADC_CH_VBG;           // bandgap as input
  DLY_us(200);                                  // bandgap settling time
  ADC_read();                                   // dummy conversion
  sum = 0;
  for(i = 64; i; i--) sum += ADC_read();        // 64 samples
  PRB_vbg = ((uint32_t)sum * PRB_vcc + 32768) >> 16; // Ubg = sum * VCC / 1024 / 64
}

// Measure output resistance of the port pins (RiL to GND and RiH to VCC)
// The current flows from one port pin via RL into the other port pin:
// VCC = I * (RiH + RL + RiL); UL = I * RiL; UH = I * RiH (drivers of PORTB and PORTC
// are assumed to be equal).
void PRB_portResistance(void) {
  uint32_t ul = 0, uh = 0;
  uint8_t  p;
  for(p = TP1; p <= TP3; p++) {
    R_PORT = RL_MSK(p);                         // RL to VCC
    R_DDR  = RL_MSK(p);
    T_DDR  = TP_MSK(p);                         // test pin directly to GND
    ul += PRB_readHR(p);                        // voltage drop of RiL
    R_PORT = 0;                                 // RL to GND
    T_PORT = TP_MSK(p);                         // test pin directly to VCC
    uh += ((uint32_t)PRB_vcc << 5) - PRB_readHR(p); // voltage drop of RiH
    PRB_off();
  }
  uint32_t ur = ((uint32_t)PRB_vcc * 3 << 5) - ul - uh; // voltage at RL
  PRB_riL = PRB_muldiv(ul, RL_VALUE, ur);
  PRB_riH = PRB_muldiv(uh, RL_VALUE, ur);
  if(PRB_riL < 50 || PRB_riL > 500) PRB_riL = 200; // not plausible: use typical values
  if(PRB_riH < 50 || PRB_riH > 500) PRB_riH = 220;
}

// Discharge the device under test, returns 0 if a voltage remains (battery?)
// All pins are pulled to GND via RL and RH, pins below 1.3V are shorted directly.
uint8_t PRB_discharge(void) {
  uint16_t u[3];
  uint16_t timeout = 500;                       // about 10 seconds
  uint8_t  p, done;
  PRB_off();
  R_DDR = RL_ALL | RH_ALL;                      // all resistors to GND
  do {
    done = 1;
    for(p = TP1; p <= TP3; p++) {
      u[p] = PRB_readFast(p);
      if(u[p] < 1300) T_DDR |= TP_MSK(p);       // low voltage: short directly to GND
      if(u[p] > 3) done = 0;                    // not yet empty
    }
    if(done) break;
    DLY_ms(15);
  } while(--timeout);
  DLY_ms(10);                                   // some extra time
  PRB_off();
  return done;
}

// ===================================================================================
// Timing Functions (Analog Comparator and Timer1)
// ===================================================================================

// Measure the time until the voltage at test pin p rises above the bandgap voltage.
// The caller has set the port directions and low levels before. The current is
// started by writing rport/tport to R_PORT/T_PORT. With delay=1 the timer starts 3us
// after the current (to skip a short current spike). Returns the time in timer ticks
// (1/F_CPU), or 0xffffffff if the voltage was not reached within maxovf * 65536 ticks.
uint32_t PRB_chargeTime(uint8_t p, uint8_t rport, uint8_t tport, uint16_t maxovf, uint8_t delay) {
  uint16_t ovf = 0;
  uint16_t icr;
  uint8_t  flags;

  // Setup comparator: bandgap at the positive, test pin at the negative input
  ADCSRA = (1<<ADIF) | ADC_PRESC;               // ADC off (to use the multiplexer)
  ADCSRB = (1<<ACME);                           // comparator input from multiplexer
  ADMUX  = ADC_REFS_AVCC | p;                   // select test pin
  ACSR   = (1<<ACBG) | (1<<ACI) | (1<<ACIC);    // bandgap, input capture by comparator
  DLY_us(200);                                  // bandgap startup time

  // Setup timer1: normal mode, capture on falling comparator output (pin > bandgap)
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1  = 0;
  TIFR1  = (1<<ICF1) | (1<<OCF1B) | (1<<OCF1A) | (1<<TOV1);

  // Start timer and current
  cli();
  if(delay) {
    R_PORT = rport;                             // start current
    T_PORT = tport;
    DLY_cycles(F_CPU / 1000000 * 3);            // wait 3us
    TIFR1  = (1<<ICF1);                         // forget events during the spike
    TCNT1  = F_CPU / 1000000 * 3 + 6;           // time already passed
    TCCR1B = (1<<ICNC1) | (1<<CS10);            // start timer
  }
  else {
    TCCR1B = (1<<ICNC1) | (1<<CS10);            // start timer, noise canceler, no prescaler
    R_PORT = rport;                             // start current
    T_PORT = tport;
  }
  sei();

  // Wait for the capture event, count overflows
  while(1) {
    flags = TIFR1;
    if(flags & (1<<ICF1)) break;                // voltage reached
    if(flags & (1<<TOV1)) {                     // timer overflow
      TIFR1 = (1<<TOV1);
      if(++ovf >= maxovf) break;                // timeout
    }
  }
  R_PORT = 0;                                   // stop current
  T_PORT = 0;
  TCCR1B = 0;                                   // stop timer
  icr = ICR1;

  // Restore ADC
  ACSR   = (1<<ACI);                            // comparator: no bandgap, no capture
  ADCSRB = 0;
  ADC_enable();

  if(!(flags & (1<<ICF1))) return 0xffffffff;   // timeout
  if((flags & (1<<TOV1)) && (icr < 0x8000)) ovf++; // overflow happened before capture
  return ((uint32_t)ovf << 16) | icr;
}

// ===================================================================================
// Arithmetic Functions
// ===================================================================================

// Calculate a * b / c with a 64-bit intermediate result, rounded
uint32_t PRB_muldiv(uint32_t a, uint32_t b, uint32_t c) {
  if(!c) return 0xffffffff;
  return ((uint64_t)a * b + (c >> 1)) / c;
}

// Logarithm to base 2 of x (x > 0) as Q16 fixed point number
static uint32_t PRB_log2(uint32_t x) {
  uint32_t r = 31UL << 16;                      // integer part: position of the MSB
  uint16_t m, bit;
  while(!(x & 0x80000000)) {                    // normalize mantissa
    x <<= 1;
    r -= 1UL << 16;
  }
  m = x >> 16;                                  // mantissa in [1,2) as Q15
  for(bit = 0x8000; bit; bit >>= 1) {           // fraction bit by bit by squaring
    uint32_t sq = (uint32_t)m * m;              // m^2 as Q30
    if(sq & 0x80000000) {                       // m^2 >= 2 ?
      m  = sq >> 16;                            // m = m^2 / 2
      r |= bit;
    }
    else m = sq >> 15;                          // m = m^2
  }
  return r;
}

// Natural logarithm of a/b (a >= b > 0) as Q16 fixed point number
uint32_t PRB_ln(uint32_t a, uint32_t b) {
  if(a <= b) return 0;
  return PRB_muldiv(PRB_log2(a) - PRB_log2(b), 45426, 65536); // * ln(2)
}
