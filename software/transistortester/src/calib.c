// ===================================================================================
// Calibration Functions for Transistor Tester                                * v1.0 *
// ===================================================================================
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#include "calib.h"

#define CAL_MAGIC     0xA7                      // marks valid calibration data

uint8_t CAL_c0[3]   = {CAP_ZERO, CAP_ZERO, CAP_ZERO};
uint8_t CAL_esr0[3] = {ESR_ZERO, ESR_ZERO, ESR_ZERO};
uint8_t CAL_valid   = 0;

// EEPROM layout
typedef struct {
  uint8_t magic;
  uint8_t c0[3];
  uint8_t esr0[3];
  uint8_t check;
} CAL_ee_t;

static CAL_ee_t EEMEM CAL_ee;

// Pins of the pin pairs (high pin, low pin) as used for the measurements
static const __flash uint8_t CAL_pins[3][2] = {{TP2, TP1}, {TP3, TP1}, {TP3, TP2}};

// Simple check sum
static uint8_t CAL_check(CAL_ee_t* d) {
  uint8_t i, sum = 0x5A;
  for(i = 0; i < 3; i++) sum += d->c0[i] + (d->esr0[i] << 1);
  return sum;
}

// Load calibration values from EEPROM
void CAL_load(void) {
  CAL_ee_t d;
  EEPROM_read_block(&d, &CAL_ee, sizeof(d));
  if((d.magic == CAL_MAGIC) && (d.check == CAL_check(&d))) {
    for(uint8_t i = 0; i < 3; i++) {
      CAL_c0[i]   = d.c0[i];
      CAL_esr0[i] = d.esr0[i];
    }
    CAL_valid = 1;
  }
}

// Save calibration values to EEPROM
void CAL_save(void) {
  CAL_ee_t d;
  d.magic = CAL_MAGIC;
  for(uint8_t i = 0; i < 3; i++) {
    d.c0[i]   = CAL_c0[i];
    d.esr0[i] = CAL_esr0[i];
  }
  d.check = CAL_check(&d);
  EEPROM_write_block(&d, &CAL_ee, sizeof(d));
  CAL_valid = 1;
}

// Measure zero ESR with shorted test pins (resistance of the test port and leads)
void CAL_zeroESR(void) {
  uint8_t  i;
  uint16_t r;
  for(i = 0; i < 3; i++) {
    CAL_esr0[i] = 0;
    r = TT_esr(CAL_pins[i][0], CAL_pins[i][1]);
    CAL_esr0[i] = (r < 90) ? r : ESR_ZERO;      // more than 0.9 Ohm: not plausible
  }
}

// Measure zero capacitance with open test pins (average of four measurements)
void CAL_zeroCap(void) {
  uint8_t  i, j;
  uint32_t c, sum;
  for(i = 0; i < 3; i++) {
    sum = 0;
    for(j = 4; j; j--) {
      c = TT_capRaw(CAL_pins[i][0], CAL_pins[i][1]);
      if(c > 190) c = CAP_ZERO;                 // not plausible
      sum += c;
    }
    CAL_c0[i] = (sum + 2) >> 2;
  }
}
