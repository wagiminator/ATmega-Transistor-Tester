// ===================================================================================
// Display Functions for Transistor Tester                                    * v1.0 *
// ===================================================================================
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#include "display.h"
#include "calib.h"
#include "ssd1306_txt.h"
#include "icons.h"

// ===================================================================================
// Text Buffer
// ===================================================================================
static char    DSP_buf[22];                     // one line of text
static uint8_t DSP_len;                         // length of text in buffer

static void DSP_clr(void) {
  DSP_len = 0;
}

static void DSP_chr(char c) {
  if(DSP_len < sizeof(DSP_buf) - 1) DSP_buf[DSP_len++] = c;
}

static void DSP_str(const __flash char* s) {
  while(*s) DSP_chr(*s++);
}

// Append unsigned decimal number
static void DSP_dec(uint32_t v) {
  char    d[10];
  uint8_t i = 0;
  do { d[i++] = '0' + v % 10; v /= 10; } while(v);
  while(i) DSP_chr(d[--i]);
}

// Append value v * 10^e with three significant digits, SI prefix and unit
static void DSP_val(uint32_t v, int8_t e, char unit) {
  static const __flash char PREFIX[] = {'p', 'n', '\x02', 'm', 0, 'k', 'M', 'G'};
  char     d[4];
  uint8_t  n, i;
  int8_t   m, p, s;
  if(!v) { DSP_chr('0'); goto unit; }
  while(v >= 10000) { v /= 10; e++; }           // cut to four digits
  if(v >= 1000) {                               // round to three digits
    v = (v + 5) / 10; e++;
    if(v >= 1000) { v /= 10; e++; }
  }
  n = 0;
  for(uint32_t t = v; t; t /= 10) d[n++] = '0' + t % 10;
  m = e + n - 1;                                // exponent of the first digit
  p = (m >= 0) ? (m / 3) * 3 : -(((2 - m) / 3) * 3);
  if(p < -12) p = -12;
  if(p >   9) p =   9;
  s = e - p;                                    // position of the decimal point
  if(s >= 0) {                                  // integer: digits and zeros
    while(n) DSP_chr(d[--n]);
    while(s--) DSP_chr('0');
  }
  else {
    s = -s;                                     // number of decimals
    if(n <= s) {                                // value below 1
      DSP_chr('0'); DSP_chr('.');
      for(i = s - n; i; i--) DSP_chr('0');
      while(n) DSP_chr(d[--n]);
    }
    else {
      while(n) {
        if(n == s) DSP_chr('.');
        DSP_chr(d[--n]);
      }
    }
  }
  if(PREFIX[(p + 12) / 3]) DSP_chr(PREFIX[(p + 12) / 3]);
  unit:
  if(unit) DSP_chr(unit);
}

// Append voltage in mV
static void DSP_mv(uint16_t mv) {
  DSP_val(mv, -3, 'V');
}

// Append pin number
static void DSP_pin(uint8_t p) {
  DSP_chr('1' + p);
}

// ===================================================================================
// Output Functions
// ===================================================================================

// Print one character (handles special characters)
static void DSP_putc(char c, uint8_t big) {
  if(c == '\x01')      OLED_drawBitmap(big ? GLYPH_OHM_BIG : GLYPH_OHM, big ? 12 : 6, big ? 2 : 1);
  else if(c == '\x02') OLED_drawBitmap(big ? GLYPH_MU_BIG  : GLYPH_MU,  big ? 12 : 6, big ? 2 : 1);
  else OLED_write(c);
}

// Print text buffer at (x, y) in small font
static void DSP_out(uint8_t x, uint8_t y) {
  OLED_cursor(x, y);
  for(uint8_t i = 0; i < DSP_len; i++) DSP_putc(DSP_buf[i], 0);
}

// Print text buffer centered at line y in big font
static void DSP_outBig(uint8_t y) {
  uint8_t w = DSP_len * 12;
  OLED_cursor((w < 128) ? (128 - w) >> 1 : 0, y);
  OLED_textsize(2);
  for(uint8_t i = 0; i < DSP_len; i++) DSP_putc(DSP_buf[i], 1);
  OLED_textsize(0);
}

// Init OLED
void DSP_init(void) {
  OLED_init();
  OLED_clear();
}

// Clear screen and draw the title bar
void DSP_screen(const __flash char* title) {
  OLED_clear();
  OLED_cursor(0, 0);
  OLED_textinvert(1);
  DSP_clr(); DSP_chr(' '); DSP_str(title);
  while(DSP_len < 21) DSP_chr(' ');
  DSP_out(0, 0);
  OLED_clearRect(2, 1);
  OLED_textinvert(0);
}

// Print flash string in line y
void DSP_line(uint8_t y, const __flash char* str) {
  DSP_clr(); DSP_str(str); DSP_out(0, y);
}

// Print flash string centered in big font at line y
void DSP_big(uint8_t y, const __flash char* str) {
  DSP_clr(); DSP_str(str); DSP_outBig(y);
}

// Print supply voltage in line 7
static void DSP_vcc(void) {
  DSP_clr(); DSP_str(FS("VCC=")); DSP_mv(PRB_vcc);
  DSP_out(0, 7);
}

// Start screen
void DSP_splash(void) {
  DSP_screen(FS("Transistor Tester"));
  DSP_big(3, FS("PRESS TEST"));
  DSP_vcc();
  DSP_line(6, CAL_valid ? FS("v1.0       calibrated") : FS("v1.0     uncalibrated"));
}

// Screen during the test
void DSP_testing(void) {
  DSP_screen(FS("Transistor Tester"));
  DSP_big(3, FS("Testing..."));
  DSP_vcc();
}

// ===================================================================================
// Result Screens
// ===================================================================================

// Draw a row of two-terminal symbols with big pin numbers at line 2:
// pins[0] icon[0] pins[1] (icon[1] pins[2])
static void DSP_row(uint8_t n, const uint8_t* pins, const __flash uint8_t* const* icons) {
  uint8_t i;
  OLED_cursor((128 - 12 - n * 44) >> 1, 2);
  OLED_textsize(2);
  for(i = 0; i <= n; i++) {
    OLED_write('1' + pins[i]);
    if(i < n) OLED_drawBitmap(icons[i], 32, 2);
  }
  OLED_textsize(0);
}

// Single two-terminal symbol between pins a and b (lower pin is printed left)
static void DSP_row1(uint8_t a, uint8_t b, const __flash uint8_t* icon, const __flash uint8_t* iconr) {
  uint8_t pins[2];
  const __flash uint8_t* ic[1];
  if(a < b) { pins[0] = a; pins[1] = b; ic[0] = icon;  }
  else      { pins[0] = b; pins[1] = a; ic[0] = iconr; }
  DSP_row(1, pins, ic);
}

// Find diode with anode a and cathode k, returns pointer or 0
static TT_diode_t* DSP_findDiode(uint8_t a, uint8_t k) {
  for(uint8_t i = 0; i < TT.ndiodes; i++) {
    if((TT.diode[i].a == a) && (TT.diode[i].k == k)) return &TT.diode[i];
  }
  return 0;
}

// Pins of the pin pair
static uint8_t DSP_pairLow(uint8_t pair)  { return (pair == 2) ? TP2 : TP1; }
static uint8_t DSP_pairHigh(uint8_t pair) { return (pair == 0) ? TP2 : TP3; }

// Three-terminal parts: transistors, FETs, thyristors, triacs
static void DSP_three(void) {
  static const __flash char LBL[5][3][3] = {
    {"B", "C", "E"}, {"G", "D", "S"}, {"G", "C", "E"}, {"G", "A", "K"}, {"G", "A2", "A1"} };
  enum { LBL_BJT, LBL_FET, LBL_IGBT, LBL_THY, LBL_TRI };
  uint8_t lbl;
  const __flash uint8_t* icon;
  TT_trans_t* t;
  TT_diode_t* d;
  uint8_t pmode = TT.mode & MODE_P;
  uint8_t p;

  t = pmode ? &TT.p : &TT.n;
  if(TT.part == PART_TRANSISTOR) {
    DSP_screen(pmode ? FS("PNP Transistor") : FS("NPN Transistor"));
    lbl  = LBL_BJT;
    icon = pmode ? ICON_PNP : ICON_NPN;
  }
  else if(TT.part == PART_THYRISTOR) {
    DSP_screen(FS("Thyristor"));
    lbl = LBL_THY; icon = ICON_THYRISTOR; t = &TT.n;
  }
  else if(TT.part == PART_TRIAC) {
    DSP_screen(FS("Triac"));
    lbl = LBL_TRI; icon = ICON_TRIAC; t = &TT.n;
  }
  else if(TT.mode & MODE_JFET) {
    DSP_screen(pmode ? FS("P-JFET") : FS("N-JFET"));
    lbl = LBL_FET; icon = pmode ? ICON_PJFET : ICON_NJFET;
  }
  else if(TT.mode & MODE_IGBT) {
    DSP_screen(pmode ? FS("P-IGBT") : FS("N-IGBT"));
    lbl = LBL_IGBT; icon = pmode ? ICON_PIGBT : ICON_NIGBT;
  }
  else if(TT.mode & MODE_D) {
    DSP_screen(pmode ? FS("P-MOSFET depletion") : FS("N-MOSFET depletion"));
    lbl = LBL_FET; icon = pmode ? ICON_PMOS_D : ICON_NMOS_D;
  }
  else {
    DSP_screen(pmode ? FS("P-MOSFET enhancement") : FS("N-MOSFET enhancement"));
    lbl = LBL_FET; icon = pmode ? ICON_PMOS_E : ICON_NMOS_E;
  }

  // Symbol
  OLED_cursor(96, 2);
  OLED_drawBitmap(icon, 32, 4);

  // Pin assignment
  DSP_clr();
  for(p = TP1; p <= TP3; p++) {
    DSP_pin(p); DSP_chr('=');
    DSP_str(LBL[lbl][(p == t->b) ? 0 : (p == t->c) ? 1 : 2]);
    DSP_chr(' ');
  }
  DSP_out(0, 2);

  // Values
  if(TT.part == PART_TRANSISTOR) {
    DSP_clr(); DSP_str(FS("hFE=")); DSP_dec(t->hfe);        DSP_out(0, 3);
    DSP_clr(); DSP_str(FS("Ube=")); DSP_mv(t->ube);         DSP_out(0, 4);
    DSP_clr(); DSP_str(FS("Ic=")); DSP_val(t->ic, -6, 'A'); DSP_out(0, 5);
  }
  else if(TT.part >= PART_THYRISTOR) {
    DSP_clr(); DSP_str(FS("Ugt=")); DSP_mv(t->ube);         DSP_out(0, 3);
  }
  else if(TT.mode & (MODE_D | MODE_JFET)) {
    DSP_clr(); DSP_str(FS("Id=")); DSP_val(t->ic, -6, 'A'); DSP_out(0, 3);
    DSP_clr(); DSP_str(FS("Ugs="));
    if(!pmode && t->ube) DSP_chr('-');
    DSP_mv(t->ube);                                          DSP_out(0, 4);
  }
  else {
    if(TT.vth) {
      DSP_clr(); DSP_str(FS("Vth="));
      if(pmode) DSP_chr('-');
      DSP_mv(TT.vth);                                        DSP_out(0, 3);
    }
    if(TT.cap.v) {
      DSP_clr(); DSP_str((TT.mode & MODE_IGBT) ? FS("Cge=") : FS("Cgs="));
      DSP_val(TT.cap.v, TT.cap.e, 'F');                      DSP_out(0, 4);
    }
  }

  // Protection diode between collector and emitter (drain and source)
  if((TT.part <= PART_FET) && !(TT.mode & MODE_JFET)) {
    d = pmode ? DSP_findDiode(t->c, t->e) : DSP_findDiode(t->e, t->c);
    if(d && (d->uf < 1600)) {
      DSP_clr(); DSP_str(FS("Diode ")); DSP_str(LBL[lbl][pmode ? 1 : 2]);
      DSP_str(FS("->")); DSP_str(LBL[lbl][pmode ? 2 : 1]);
      DSP_str(FS(" Uf=")); DSP_mv(d->uf);
      DSP_out(0, 7);
    }
  }
}

// Diodes
static void DSP_diodes(void) {
  TT_diode_t* d = &TT.diode[0];
  uint8_t i;
  if(TT.ndiodes == 1) {
    DSP_screen(FS("Diode"));
    DSP_row1(d->a, d->k, ICON_DIODE, ICON_DIODE_R);
    DSP_clr(); DSP_mv(d->uf); DSP_outBig(4);
    if(TT.cap.v) {
      DSP_clr(); DSP_str(FS("C=")); DSP_val(TT.cap.v, TT.cap.e, 'F'); DSP_out(0, 6);
    }
    DSP_clr();
    if(TT.ir) { DSP_str(FS("Ir=")); DSP_val(TT.ir, -9, 'A'); }
    else        DSP_str(FS("Ir<1nA"));
    DSP_out(0, 7);
    return;
  }
  DSP_screen(FS("Diodes"));
  for(i = 0; i < TT.ndiodes; i++, d++) {
    DSP_clr();
    if(d->a < d->k) { DSP_pin(d->a); DSP_str(FS(" ->|- ")); DSP_pin(d->k); }
    else            { DSP_pin(d->k); DSP_str(FS(" -|<- ")); DSP_pin(d->a); }
    DSP_str(FS("  Uf=")); DSP_mv(d->uf);
    DSP_out(0, 2 + i);
  }
}

// Resistors and inductors
static void DSP_resistors(void) {
  static const __flash uint8_t* const RR[2] = {ICON_RESISTOR, ICON_RESISTOR};
  uint8_t r1, r2, pins[3];
  if(TT.nres == 1) {
    r1 = TT.reslist[0];
    if(TT.ind.v) {
      DSP_screen(FS("Inductor"));
      DSP_row1(DSP_pairLow(r1), DSP_pairHigh(r1), ICON_INDUCTOR, ICON_INDUCTOR);
      DSP_clr(); DSP_val(TT.ind.v, TT.ind.e, 'H'); DSP_outBig(4);
      DSP_clr(); DSP_str(FS("R="));
    }
    else {
      DSP_screen(FS("Resistor"));
      DSP_row1(DSP_pairLow(r1), DSP_pairHigh(r1), ICON_RESISTOR, ICON_RESISTOR);
      DSP_clr();
    }
    if(TT.esr != 0xffff) DSP_val(TT.esr, -2, '\x01');      // small resistor via ESR
    else                 DSP_val(TT.resval[r1], -1, '\x01');
    if(TT.ind.v) DSP_out(0, 6);
    else         DSP_outBig(4);
    return;
  }

  // Two resistors (or three: the biggest is the sum of the other two, potentiometer)
  r1 = TT.reslist[0]; r2 = TT.reslist[1];
  if(TT.nres == 3) {
    uint8_t big = 0;
    if(TT.resval[1] > TT.resval[big]) big = 1;
    if(TT.resval[2] > TT.resval[big]) big = 2;
    r1 = (big == 0) ? 1 : 0;
    r2 = (big == 2) ? 1 : 2;
  }
  DSP_screen(FS("Resistors"));
  pins[1] = 3 - r1 - r2;                        // common pin of both pairs
  pins[0] = DSP_pairLow(r1)  + DSP_pairHigh(r1) - pins[1];
  pins[2] = DSP_pairLow(r2)  + DSP_pairHigh(r2) - pins[1];
  if(pins[0] > pins[2]) {                       // lower pin left
    uint8_t t = r1; r1 = r2; r2 = t;
    t = pins[0]; pins[0] = pins[2]; pins[2] = t;
  }
  DSP_row(2, pins, RR);
  DSP_clr(); DSP_val(TT.resval[r1], -1, '\x01'); DSP_outBig(4);
  DSP_clr(); DSP_val(TT.resval[r2], -1, '\x01'); DSP_outBig(6);
}

// Capacitor
static void DSP_capacitor(void) {
  DSP_screen(FS("Capacitor"));
  DSP_row1(TT.ca, TT.cb, ICON_CAPACITOR, ICON_CAPACITOR);
  DSP_clr(); DSP_val(TT.cap.v, TT.cap.e, 'F'); DSP_outBig(4);
  if(TT.esr != 0xffff) {
    DSP_clr(); DSP_str(FS("ESR=")); DSP_val(TT.esr, -2, '\x01'); DSP_out(0, 6);
  }
  if(TT.vloss) {
    DSP_clr(); DSP_str(FS("Vloss=")); DSP_val(TT.vloss, -1, '%'); DSP_out(0, 7);
  }
}

// Show the test result
void DSP_result(void) {
  switch(TT.part) {
    case PART_TRANSISTOR:
    case PART_FET:
    case PART_THYRISTOR:
    case PART_TRIAC:      DSP_three(); break;
    case PART_DIODE:      DSP_diodes(); break;
    case PART_RESISTOR:   DSP_resistors(); break;
    case PART_CAPACITOR:  DSP_capacitor(); break;
    case PART_CELL:
      DSP_screen(FS("Warning"));
      DSP_line(3, FS("Discharge failed!"));
      DSP_line(4, FS("Voltage source or"));
      DSP_line(5, FS("battery connected?"));
      break;
    default:
      DSP_screen(FS("Unknown part"));
      DSP_line(3, FS("No, unknown or"));
      DSP_line(4, FS("damaged part"));
      break;
  }
}

// ===================================================================================
// Calibration Screen
// ===================================================================================
void DSP_calibration(void) {
  uint8_t i;
  DSP_screen(FS("Selftest"));
  DSP_clr(); DSP_str(FS("VCC=")); DSP_mv(PRB_vcc);
  DSP_str(FS(" Vbg=")); DSP_mv(PRB_vbg);                   DSP_out(0, 2);
  DSP_clr(); DSP_str(FS("RiL=")); DSP_val(PRB_riL, -1, '\x01');
  DSP_str(FS(" RiH=")); DSP_val(PRB_riH, -1, '\x01');       DSP_out(0, 3);
  DSP_clr(); DSP_str(FS("C0="));
  for(i = 0; i < 3; i++) { if(i) DSP_chr('/'); DSP_dec(CAL_c0[i]); }
  DSP_str(FS("pF"));                                        DSP_out(0, 4);
  DSP_clr(); DSP_str(FS("R0="));
  for(i = 0; i < 3; i++) { if(i) DSP_chr(' '); DSP_val(CAL_esr0[i], -2, '\x01'); }
  DSP_out(0, 5);
  DSP_line(7, FS("Press TEST"));
}
