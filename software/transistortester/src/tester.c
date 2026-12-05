// ===================================================================================
// Part Detection and Measurement Functions for Transistor Tester             * v1.0 *
// ===================================================================================
//
// The measurement principles follow the AVR Transistortester by Markus Frejek and
// Karl-Heinz Kuebbeler (https://www.mikrocontroller.net/articles/AVR_Transistortester).
// The code is a new implementation.
//
// 2026 by Stefan Wagner:   https://github.com/wagiminator

#include <string.h>
#include "tester.h"
#include "calib.h"

TT_t TT;                                        // results of the test run

// Clear all results
void TT_clear(void) {
  memset(&TT, 0, sizeof(TT));
  TT.esr = 0xffff;                              // ESR unknown
}

// ===================================================================================
// Helper Functions
// ===================================================================================

// Current gain hFE = (uc / rc) / (ub / RH); uc, ub in mV, rc in 0.1 Ohm
static uint16_t TT_hfeRH(uint16_t uc, uint32_t rc, uint16_t ub) {
  if(!ub) ub = 1;
  uint32_t h = PRB_muldiv(uc, (uint32_t)RH_VALUE * 10, rc * ub);
  return (h > 65535) ? 65535 : h;
}

// Voltage difference to VCC
static uint16_t TT_vccDiff(uint16_t u) {
  return (u < PRB_vcc) ? PRB_vcc - u : 0;
}

// Save pins of an N type part (base/gate = tri, collector/drain = hi, emitter = lo)
static void TT_saveN(uint8_t hi, uint8_t lo, uint8_t tri, uint8_t update) {
  TT.n.count++;
  if(update) { TT.n.b = tri; TT.n.c = hi; TT.n.e = lo; }
}

// Save pins of a P type part (base/gate = tri, collector/drain = lo, emitter = hi)
static void TT_saveP(uint8_t hi, uint8_t lo, uint8_t tri, uint8_t update) {
  TT.p.count++;
  if(update) { TT.p.b = tri; TT.p.c = lo; TT.p.e = hi; }
}

// Charge test pin p via RL for 10ms to VCC (high = 1) or GND, then release it
static void TT_chargePin(uint8_t p, uint8_t high) {
  uint8_t ddr = R_DDR;
  if(high) R_PORT |= RL_MSK(p);
  else     R_PORT &= ~RL_MSK(p);
  R_DDR = ddr | RL_MSK(p);
  DLY_ms(10);
  R_DDR = ddr;
  R_PORT &= ~RL_MSK(p);
}

// ===================================================================================
// Check Diode (forward direction hi -> lo)
// ===================================================================================
// Returns 1 if a diode or a charging capacitor was found (no resistor check needed)
static uint8_t TT_checkDiode(uint8_t hi, uint8_t lo, uint8_t tri) {
  uint16_t u1, u2, h1, h2, uf, ul, du;
  uint8_t  i;

  // Discharge: hi and lo shorted to GND until the voltage is gone
  PRB_off();
  R_DDR = RH_MSK(hi);                           // hi via RH to GND during discharge
  for(i = 200; i; i--) {
    T_DDR = TP_MSK(hi) | TP_MSK(lo);            // short hi and lo to GND
    DLY_ms(5);
    T_DDR = TP_MSK(lo);                         // only lo to GND
    if(PRB_readFast(hi) < 19) break;
  }

  // Forward voltage with RL (about 6mA) and RH (about 10uA), lo directly to GND.
  // A MOSFET gate (tri) is charged first to VCC (P-channel off), then to GND
  // (N-channel off); the higher voltage belongs to the diode, not to the channel.
  R_PORT = RL_MSK(hi); R_DDR = RL_MSK(hi);      // hi via RL to VCC
  TT_chargePin(tri, 1);                         // gate to VCC
  u1 = PRB_read5ms(hi) - PRB_read(lo);
  R_PORT = RH_MSK(hi); R_DDR = RH_MSK(hi);      // hi via RH to VCC
  h1 = PRB_read5ms(hi);
  R_PORT = RL_MSK(hi); R_DDR = RL_MSK(hi);      // hi via RL to VCC
  TT_chargePin(tri, 0);                         // gate to GND
  u2 = PRB_read5ms(hi) - PRB_read(lo);
  du = PRB_read5ms(hi) - PRB_read(lo);          // again: a capacitor still charges
  if(du > u2 + 20) {                            // voltage rises -> capacitor
    PRB_off();
    return 1;
  }
  R_PORT = RH_MSK(hi); R_DDR = RH_MSK(hi);      // hi via RH to VCC
  h2 = PRB_read5ms(hi);
  PRB_off();

  if(u1 > u2) { uf = u1; ul = h1; }             // the higher value wins
  else        { uf = u2; ul = h2; }

  // A diode has a voltage that depends only a little on the current,
  // a resistor has a voltage proportional to the current.
  du = ul >> 3;
  if(du > 200) du = 200;
  if( (uf > 150) && (uf < PRB_vcc - 360) && (ul < uf) && (uf > ul + du) &&
      (ul > ((uf < 1000) ? (uf / 100) : (uf >> 4))) ) {
    if(TT.part < PART_DIODE) TT.part = PART_DIODE;
    if(TT.ndiodes < 6) {
      TT.diode[TT.ndiodes].a  = hi;
      TT.diode[TT.ndiodes].k  = lo;
      TT.diode[TT.ndiodes].uf = uf;
      TT.ndiodes++;
    }
    return 1;
  }
  return 0;
}

// ===================================================================================
// Check Resistor (between hi and lo)
// ===================================================================================

// Wait until the voltage at pin p is stable, return it in 1/32 mV
static uint32_t TT_stable(uint8_t p) {
  uint32_t u, last = 0;
  uint8_t  i;
  for(i = 100; i; i--) {
    DLY_ms(5);
    u = PRB_readHR(p);
    if(((u > last) ? u - last : last - u) < 3 * 32) return u;
    last = u;
  }
  return 0xffffffff;                            // not stable
}

static void TT_checkResistor(uint8_t hi, uint8_t lo) {
  uint32_t ah, al, bh, bl, r1, r2, r;
  uint32_t vcc32 = (uint32_t)PRB_vcc << 5;
  uint16_t hh, hl;
  uint8_t  w1, w2, i;
  uint8_t  pair = TT_pair(hi, lo);

  if(TT.n.count + TT.p.count) return;           // no resistors at transistors
  for(i = 0; i < TT.ndiodes; i++) {             // no resistor where a diode is
    if((TT.diode[i].a + TT.diode[i].k) == (hi + lo)) return;
  }

  // Direction A: hi via RL to VCC, lo directly to GND
  T_DDR  = TP_MSK(lo);
  R_PORT = RL_MSK(hi); R_DDR = RL_MSK(hi);
  ah = TT_stable(hi);
  if(ah == 0xffffffff) goto done;
  al = PRB_readHR(lo);
  if(al > ah) al = ah;
  R_PORT = 0; R_DDR = RH_MSK(hi);               // hi via RH to GND
  if(PRB_read5ms(hi) > 20) goto done;           // voltage remains: no resistor
  R_PORT = RH_MSK(hi);                          // hi via RH to VCC
  hh = PRB_read5ms(hi);

  // Direction B: hi directly to VCC, lo via RL to GND
  T_PORT = TP_MSK(hi); T_DDR = TP_MSK(hi);
  R_PORT = 0; R_DDR = RL_MSK(lo);
  bl = TT_stable(lo);
  if(bl == 0xffffffff) goto done;
  bh = PRB_readHR(hi);
  if(bh < bl) bh = bl;
  R_DDR = RH_MSK(lo);                           // lo via RH to GND
  hl = PRB_read5ms(lo);

  // A resistor lets the voltage break down with the small current of RH
  if((ah < (4400UL << 5)) && (hh > 97)) goto done;
  if(hh >= PRB_vcc - 28) goto done;             // nearly no current: > 60MOhm

  if(bl < (169UL << 5)) {
    // High resistance: use the two measurements with RH (470k)
    if(hl < 38) goto done;                      // too high
    r1 = PRB_muldiv(RH_VALUE, hh, TT_vccDiff(hh)) * 10;
    r2 = PRB_muldiv(RH_VALUE, TT_vccDiff(hl), hl) * 10;
    w1 = (hh < 990) ? 4 : 1;                    // internal reference: better resolution
    w2 = (hl < 990) ? 4 : 1;
  }
  else {
    // Low resistance: use the two measurements with RL (680)
    r1 = PRB_muldiv(PRB_RLH, ah - al, vcc32 - ah);
    r2 = PRB_muldiv(PRB_RLL, bh - bl, bl);
    w1 = (ah < (990UL << 5)) ? 4 : 1;
    w2 = (bl < (990UL << 5)) ? 4 : 1;
  }
  r = (r1 * w1 + r2 * w2) / (w1 + w2);          // weighted average

  // Compare with the measurement in the other direction
  if(TT.part < PART_TRANSISTOR) {
    if(TT.reschk[pair]) {
      r1 = TT.resval[pair];
      r2 = (r > r1) ? r - r1 : r1 - r;
      if(r2 * 10 < r + r1 + 100) {              // both directions match (< ~10%)
        if(TT.part < PART_DIODE) TT.part = PART_RESISTOR;
        TT.reschk[pair] = 2;
        TT.resval[pair] = (r + r1) >> 1;
        TT.reslist[TT.nres++] = pair;
      }
    }
    else {
      TT.resval[pair] = r;                      // first direction
      TT.reschk[pair] = 1;
    }
  }

  done:
  PRB_off();
}

// ===================================================================================
// Check Pin Combination for Semiconductors
// ===================================================================================
// hi:  pin which is switched to VCC
// lo:  pin which is switched to GND
// tri: pin which controls the part (base, gate)
void TT_checkPins(uint8_t hi, uint8_t lo, uint8_t tri) {
  uint8_t  hiT = TP_MSK(hi), loT = TP_MSK(lo);
  uint8_t  hiL = RL_MSK(hi), loL = RL_MSK(lo), triL = RL_MSK(tri);
  uint8_t  triH = RH_MSK(tri);
  uint16_t vCEs, otr, lp1, lp2, hp1, hp2, hp3, hp4, tp1, tp2, vn, vp, rhp, rtp;
  uint16_t hfe;

  // --- Common emitter circuit for P type: hi directly to VCC, lo via RL to GND ---
  T_PORT = hiT; T_DDR = hiT;
  R_PORT = triL; R_DDR = loL | triL;            // tri via RL to VCC (P type off)
  vCEs = PRB_read5ms(lo);
  R_DDR = loL;                                  // tri open
  otr = PRB_read5ms(lo);
  R_DDR = 0;                                    // release current (thyristor, triac)
  DLY_ms(10);
  R_PORT = 0; R_DDR = loL | triL;               // tri via RL to GND (P type on)
  lp2 = PRB_read5ms(lo);
  vp = PRB_diff(lp2, vCEs);

  // --- Common emitter circuit for N type: lo directly to GND, hi via RL to VCC ---
  T_PORT = 0; T_DDR = loT;
  R_PORT = hiL | triL; R_DDR = hiL | triL;      // tri via RL to VCC (N type on)
  hp1 = TT_vccDiff(PRB_read5ms(hi));
  R_PORT = 0;                                   // release current (thyristor, triac)
  DLY_ms(10);
  R_PORT = hiL;                                 // tri via RL to GND (N type off)
  hp2 = TT_vccDiff(PRB_read5ms(hi));
  R_DDR = hiL;                                  // tri open
  hp3 = TT_vccDiff(PRB_read5ms(hi));
  vn = PRB_diff(hp1, hp2);

  if((vn < 288) && (vp < 288)) goto diode;      // tri has no influence
  if((hp2 + vp) < (vCEs + vn)) {                // N type: use its leakage values
    vCEs = hp2;
    otr  = hp3;
  }

  // All transistors found (a triac shows NPN and PNP with the same base)
  if((TT.n.count + TT.p.count) > 1) {
    if(!((TT.n.count == 1) && (TT.n.b == TT.p.b))) goto diode;
  }

  // --- Current without control: JFET or depletion MOSFET ---
  if((vCEs > 115) && ((vCEs << 1) + 20 > otr)) {
    // N-channel: hi directly to VCC, lo via RL to GND, gate via RH to GND / VCC
    T_PORT = hiT; T_DDR = hiT;
    R_PORT = 0; R_DDR = loL | triH;
    lp1 = PRB_read10ms(lo);
    tp1 = PRB_read(tri);
    R_PORT = triH;
    lp2 = PRB_read10ms(lo);
    if(lp2 > lp1 + 599) {
      T_PORT = 0; T_DDR = loT;                  // gate voltage: MOSFET or JFET?
      R_PORT = triH | hiL; R_DDR = triH | hiL;
      tp2 = PRB_read10ms(tri);
      TT.part = PART_FET;
      TT.mode = MODE_D | ((tp2 > PRB_vcc - 1089) ? MODE_MOS : MODE_JFET);
      TT.n.ube = (lp1 > tp1) ? lp1 - tp1 : 0;   // -Vgs at drain current
      TT.n.ic  = PRB_muldiv(lp1, 10000, PRB_RLL); // drain current in uA
      TT.n.count++;                             // count as two
      TT_saveN(hi, lo, tri, 1);
      goto clean;
    }
    // P-channel: lo directly to GND, hi via RL to VCC, gate via RH to VCC / GND
    T_PORT = 0; T_DDR = loT;
    R_PORT = triH | hiL; R_DDR = triH | hiL;
    hp1 = PRB_read10ms(hi);
    tp1 = PRB_read(tri);
    R_PORT = hiL;
    hp2 = PRB_read10ms(hi);
    if(hp1 > hp2 + 599) {
      T_PORT = hiT; T_DDR = hiT;                // gate voltage: MOSFET or JFET?
      tp2 = PRB_read10ms(tri);
      TT.part = PART_FET;
      TT.mode = MODE_P | MODE_D | ((tp2 < 977) ? MODE_MOS : MODE_JFET);
      TT.p.ube = (tp1 > hp1) ? tp1 - hp1 : 0;   // Vgs at drain current
      TT.p.ic  = PRB_muldiv(TT_vccDiff(hp1), 10000, PRB_RLH);
      TT.p.count++;                             // count as two
      TT_saveP(hi, lo, tri, 1);
      goto clean;
    }
    goto diode;
  }

  // --- PNP or P-channel E-MOSFET: hi (emitter) to VCC, lo (collector) via RL ---
  PRB_off();
  T_PORT = hiT; T_DDR = hiT;
  R_DDR = loL | triL;                           // base via RL to GND
  lp1 = PRB_read5ms(lo);
  if(lp1 > 3422) {                              // part conducts
    R_DDR = loL | triH;                         // base via RH to GND
    lp1 = PRB_read10ms(lo);
    tp2 = PRB_read(tri);
    hp2 = PRB_read(hi);
    R_PORT = triH;                              // base via RH to emitter level:
    lp2 = PRB_read5ms(lo);                      // a PNP stops, a triac keeps conducting
    R_DDR = 0;                                  // release current
    DLY_ms(10);
    if(lp2 > 1000) goto npn;                    // latched: thyristor or triac
    if(tp2 > 2000) {                            // base current flows: PNP
      uint8_t update = 0;
      TT.part = PART_TRANSISTOR;
      TT.mode = MODE_P;
      // common emitter: hFE = Ic / Ib
      hfe = TT_hfeRH((lp1 > otr) ? lp1 - otr : lp1, PRB_RLL, tp2);
      if((TT.p.count == 0) || (hfe > TT.p.hfe)) {
        TT.p.hfe = hfe;
        TT.p.ube = (hp2 > tp2) ? hp2 - tp2 : 0;
        TT.p.ic  = PRB_muldiv(lp1, 10000, PRB_RLL);
        update = 1;
      }
      // common collector: emitter via RL to VCC, collector to GND, base via RH to GND
      T_PORT = 0; T_DDR = loT;
      R_PORT = hiL; R_DDR = hiL | triH;
      hp1 = PRB_read5ms(hi);
      rhp = TT_vccDiff(hp1);
      tp1 = PRB_read(tri);
      if(rhp > otr + 100) hfe = TT_hfeRH(rhp - otr, PRB_RLH, tp1);
      else {                                    // low gain: base via RL to GND
        R_DDR = hiL | triL;
        hp1 = PRB_read5ms(hi);
        rhp = TT_vccDiff(hp1);
        tp1 = PRB_read(tri);
        if(!tp1) tp1 = 1;
        hfe = (rhp > tp1) ? (rhp - tp1) / tp1 : 0;
      }
      if(hfe > TT.p.hfe) {
        TT.p.hfe = hfe;
        TT.p.ube = (hp1 > tp1) ? hp1 - tp1 : 0;
        TT.p.ic  = PRB_muldiv(rhp, 10000, PRB_RLH);
        update = 1;
      }
      TT_saveP(hi, lo, tri, update);
      goto clean;
    }
    if((otr < 97) && (lp1 > 2000)) {            // gate isolated: P-channel E-MOSFET
      TT.part = PART_FET;
      TT.mode = MODE_P | ((hp2 > lp1 + 250) ? MODE_IGBT : MODE_MOS);
      TT.p.count++;                             // count as two
      TT_saveP(hi, lo, tri, 1);
      goto clean;
    }
  }

  // --- NPN, N-channel E-MOSFET, thyristor or triac: lo (emitter) to GND ---
  npn:
  PRB_off();
  T_DDR = loT;
  R_PORT = hiL | triL; R_DDR = hiL | triL;      // collector and base via RL to VCC
  hp1 = PRB_read5ms(hi);
  if(hp1 < PRB_vcc - 600) {                     // part conducts
    tp1 = PRB_read(tri) - PRB_read(lo);         // gate-cathode voltage (thyristor)

    // Thyristor: current must remain without gate current and stop without anode current
    R_PORT = hiL;                               // gate via RL to GND
    hp4 = PRB_read5ms(hi);
    R_DDR = hiL;                                // gate open
    hp3 = PRB_read5ms(hi);
    R_PORT = 0;                                 // anode current off
    DLY_ms(5);
    R_PORT = hiL;                               // anode current on again
    hp2 = PRB_read5ms(hi);
    if((hp3 < 1600) && (hp2 > PRB_vcc - 600) && (hp1 + 150 > hp4)) {
      TT.part = PART_THYRISTOR;
      TT.n.ube = tp1;
      TT.n.count++;                             // count as two
      // Triac: check the other direction (lo to VCC, hi via RL to GND)
      PRB_off();
      T_PORT = loT; T_DDR = loT;
      DLY_ms(5);
      R_DDR = hiL;                              // hi via RL to GND
      if(PRB_read5ms(hi) > 244) goto saveN;     // current without gate: no triac
      R_DDR = hiL | triL;                       // gate via RL to GND: trigger
      if(PRB_read5ms(tri) < 977) goto saveN;
      if(PRB_read(hi) < 733) goto saveN;        // no current: no triac
      R_DDR = hiL;                              // gate open
      if(PRB_read5ms(hi) < 733) goto saveN;     // current must remain
      R_PORT = hiL;                             // current off
      DLY_ms(5);
      R_PORT = 0;
      if(PRB_read5ms(hi) > 244) goto saveN;     // must stay off
      TT.part = PART_TRIAC;
      saveN:
      TT_saveN(hi, lo, tri, 1);
      goto clean;
    }

    // NPN or N-channel E-MOSFET: charge gate, then base via RH to VCC
    PRB_off();
    T_DDR = loT;
    R_PORT = triL; R_DDR = triL;                // charge gate
    DLY_ms(5);
    R_PORT = hiL | triH; R_DDR = hiL | triH;    // base via RH to VCC
    hp2 = PRB_read5ms(hi);
    rhp = TT_vccDiff(hp2);
    tp2 = PRB_read(tri);
    rtp = TT_vccDiff(tp2);
    lp2 = PRB_read(lo);
    if(rtp > 2557) {                            // base current flows: NPN
      uint8_t update = 0;
      TT.part = PART_TRANSISTOR;
      TT.mode = 0;
      // common emitter: hFE = Ic / Ib
      hfe = TT_hfeRH((rhp > otr) ? rhp - otr : rhp, PRB_RLH, rtp);
      if((TT.n.count == 0) || (hfe > TT.n.hfe)) {
        TT.n.hfe = hfe;
        TT.n.ube = (tp2 > lp2) ? tp2 - lp2 : 0;
        TT.n.ic  = PRB_muldiv(rhp, 10000, PRB_RLH);
        update = 1;
      }
      // common collector: collector to VCC, emitter via RL to GND, base via RH to VCC
      T_PORT = hiT; T_DDR = hiT;
      R_PORT = triH; R_DDR = loL | triH;
      lp1 = PRB_read5ms(lo);
      tp1 = PRB_read(tri);
      rtp = TT_vccDiff(tp1);
      if(lp1 > otr + 100) hfe = TT_hfeRH(lp1 - otr, PRB_RLL, rtp);
      else {                                    // low gain: base via RL to VCC
        R_PORT = triL; R_DDR = loL | triL;
        lp1 = PRB_read5ms(lo);
        tp1 = PRB_read(tri);
        rtp = TT_vccDiff(tp1);
        if(!rtp) rtp = 1;
        hfe = (lp1 > rtp) ? (lp1 - rtp) / rtp : 0;
      }
      if(hfe > TT.n.hfe) {
        TT.n.hfe = hfe;
        TT.n.ube = (tp1 > lp1) ? tp1 - lp1 : 0;
        TT.n.ic  = PRB_muldiv(lp1, 10000, PRB_RLL);
        update = 1;
      }
      TT_saveN(hi, lo, tri, update);
      goto clean;
    }
    if((otr < 97) && (rhp > 3400)) {            // gate isolated: N-channel E-MOSFET
      TT.part = PART_FET;
      TT.mode = (hp2 > lp2 + 250) ? MODE_IGBT : MODE_MOS;
      TT.n.count++;                             // count as two
      TT_saveN(hi, lo, tri, 1);
      goto clean;
    }
  }
  PRB_off();

  // --- Diode and resistor ---
  diode:
  PRB_off();
  if((otr < 455) || !TT_checkDiode(hi, lo, tri)) TT_checkResistor(hi, lo);

  clean:
  PRB_off();
}

// ===================================================================================
// Gate Threshold Voltage of E-MOSFET and IGBT
// ===================================================================================
// The gate is charged slowly via RH until the drain switches (digital input).
void TT_gateThreshold(void) {
  TT_trans_t* t = (TT.mode & MODE_P) ? &TT.p : &TT.n;
  uint8_t  g = t->b, d = t->c, s = t->e;
  uint32_t sum = 0, timeout;
  uint8_t  i, ok = 0;

  PRB_off();
  ADMUX = (1<<REFS0) | g;                       // ADC: gate, AVCC reference
  for(i = 8; i; i--) {
    if(TT.mode & MODE_P) {
      T_PORT = TP_MSK(s); T_DDR = TP_MSK(s);    // source to VCC
      R_PORT = RL_MSK(g); R_DDR = RL_MSK(d) | RL_MSK(g); // drain via RL to GND
      DLY_ms(10);                               // gate to VCC: off
      R_PORT = 0; R_DDR = RL_MSK(d) | RH_MSK(g);// gate slowly to GND
      timeout = 200000;
      while(!(T_PIN & TP_MSK(d)) && --timeout); // wait until drain goes high
    }
    else {
      T_DDR = TP_MSK(s);                        // source to GND
      R_PORT = RL_MSK(d); R_DDR = RL_MSK(d) | RL_MSK(g);
      DLY_ms(10);                               // gate to GND: off
      R_PORT = RL_MSK(d) | RH_MSK(g);           // gate slowly to VCC
      R_DDR  = RL_MSK(d) | RH_MSK(g);
      timeout = 200000;
      while((T_PIN & TP_MSK(d)) && --timeout);  // wait until drain goes low
    }
    R_DDR = RL_MSK(d);                          // release gate (holds its voltage)
    if(!timeout) break;
    sum += ADC_read();                          // gate voltage
    ok++;
  }
  PRB_off();
  if(ok) {
    sum = (sum * PRB_vcc + (ok * 512UL)) / ((uint32_t)ok << 10);
    TT.vth = (TT.mode & MODE_P) ? TT_vccDiff(sum) : sum;
  }
}

// ===================================================================================
// Capacitance
// ===================================================================================

// Charge time with RH until the bandgap voltage is reached, converted to pF
// (without zero offset). Returns 0xffffffff if the time is too long (> 50uF).
uint32_t TT_capRaw(uint8_t hi, uint8_t lo) {
  uint32_t t, lq, den;
  PRB_discharge();
  T_DDR  = (TT.part == PART_FET) ? (TP_ALL & ~TP_MSK(hi)) : TP_MSK(lo);
  R_PORT = 0; R_DDR = RH_MSK(hi);               // hi via RH to GND
  t = PRB_chargeTime(hi, RH_MSK(hi), 0, 1600, 0);// charge via RH to VCC (max 13s)
  PRB_off();
  if(t == 0xffffffff) return t;
  // C = t / (RH * ln(VCC / (VCC - Uth)))
  lq  = PRB_ln(PRB_vcc, PRB_vcc - PRB_vbg - CAP_COMP_OFFSET);
  den = (RH_VALUE + PRB_riH / 10);
  return ((uint64_t)t * (1000000000000ULL / F_CPU) * 65536 + ((uint64_t)den * lq >> 1))
         / ((uint64_t)den * lq);
}

// Measure capacitance between hi and lo, returns 1 if a capacitor was found
static uint8_t TT_capMeasure(uint8_t hi, uint8_t lo, TT_val_t* c, uint16_t* vloss) {
  int16_t  u = 0, u2, res;
  uint16_t n, i, loss;
  uint32_t lq;

  *vloss = 0;
  PRB_discharge();
  T_DDR = TP_MSK(lo);                           // lo directly to GND
  res = PRB_read(hi);                           // residual voltage

  // Charge with RL in 10ms pulses until the voltage is above 300mV
  for(n = 0; n < 500; n++) {
    R_PORT = RL_MSK(hi); R_DDR = RL_MSK(hi);    // hi via RL to VCC
    DLY_ms(10);
    R_DDR = 0; R_PORT = 0;                      // current off
    DLY_us(500);
    u = PRB_read(hi) - res;
    if(u > 300) break;                          // enough voltage
    if((n > 125) && (u < 75)) break;            // too slow: shorted or > 100mF
  }
  if(u <= 300) goto none;

  if((n == 0) && (u > 1300)) {
    // Small capacitor (< 50uF): measure time with RH and comparator
    uint32_t pf = TT_capRaw(hi, lo);
    uint8_t  c0 = CAL_c0[TT_pair(hi, lo)];
    if(pf == 0xffffffff) goto none;
    pf = (pf > c0) ? pf - c0 : 0;
    if(pf < 25) goto none;                      // too small
    c->v = pf;
    c->e = -12;
    return 1;
  }

  // Big capacitor: does it hold the voltage?
  for(i = 0; i <= n; i++) DLY_ms(5);            // wait half the charge time
  u2 = PRB_read(hi) - res;
  loss = (u > u2) ? u - u2 : 0;
  if(loss > 200) goto none;                     // does not hold: no capacitor
  *vloss = (uint32_t)loss * 1000 / u;           // voltage loss in 0.1%
  // C = t / (R * ln(VCC / (VCC - U))), t = (n+1) * 10ms, C in nF
  lq = PRB_ln(PRB_vcc, PRB_vcc - u - loss);
  c->v = ((uint64_t)(n + 1) * 100000000ULL * 65536) / ((uint64_t)(PRB_RLH + PRB_riL) * lq);
  c->e = -9;
  PRB_off();
  return 1;

  none:
  PRB_off();
  return 0;
}

// Compare two values: 1 if a > b
static uint8_t TT_valGreater(TT_val_t* a, TT_val_t* b) {
  uint32_t va = a->v, vb = b->v;
  int8_t   ea = a->e, eb = b->e;
  while(ea > eb) { if(vb < 1000) vb = 0; vb /= 1000; eb += 3; } // not exact, fine for
  while(eb > ea) { va /= 1000; ea += 3; }       // the comparison of found capacitors
  return va > vb;
}

// Measure capacitance between hi and lo, keep the biggest capacitor
void TT_capacitance(uint8_t hi, uint8_t lo) {
  TT_val_t c;
  uint16_t vloss;
  uint8_t  i;
  if(TT.part == PART_RESISTOR) return;
  for(i = 0; i < TT.ndiodes; i++) {             // diode in forward direction
    if((TT.diode[i].a == hi) && (TT.diode[i].k == lo) && (TT.diode[i].uf < 1500)) return;
  }
  if(!TT_capMeasure(hi, lo, &c, &vloss)) return;
  if(TT.ndiodes) return;                        // reverse diode, no capacitor
  TT.part = PART_CAPACITOR;
  if(!TT.cap.v || TT_valGreater(&c, &TT.cap)) {
    TT.cap   = c;
    TT.vloss = vloss;
    TT.ca    = lo;
    TT.cb    = hi;
  }
}

// Measure capacitance of a diode or FET gate (no decision about the part)
void TT_partCap(uint8_t hi, uint8_t lo) {
  uint16_t vloss;
  if(!TT_capMeasure(hi, lo, &TT.cap, &vloss)) TT.cap.v = 0;
}

// Capacitance in nF (for ESR and voltage loss)
static uint32_t TT_capNF(void) {
  return (TT.cap.e == -12) ? TT.cap.v / 1000 : TT.cap.v;
}

// ===================================================================================
// Voltage Loss of a Capacitor
// ===================================================================================
// The capacitor is charged to about half VCC with RL, then the voltage drop during
// twice the charge time is measured.
void TT_vloss(void) {
  uint32_t cnf = TT_capNF();
  uint16_t u0, u1, u2, i;
  if(TT.vloss || (cnf < 5) || (cnf > 50000)) return;
  PRB_discharge();
  T_DDR = TP_MSK(TT.ca);                        // low side directly to GND
  u0 = PRB_readFast(TT.cb);
  R_PORT = RL_MSK(TT.cb); R_DDR = RL_MSK(TT.cb);// charge via RL
  for(i = cnf >> 1; i; i--) DLY_us(1);
  R_DDR = 0; R_PORT = 0;
  u1 = PRB_readFast(TT.cb);
  for(i = cnf; i; i--) DLY_us(1);               // wait twice the charge time
  u2 = PRB_readFast(TT.cb);
  PRB_off();
  if((u1 > u0 + 100) && (u1 > u2)) TT.vloss = (uint32_t)(u1 - u2) * 1000 / (u1 - u0);
}

// ===================================================================================
// ESR and Small Resistances
// ===================================================================================
// Short current pulses via RL alternate between both directions, so the capacitor
// voltage swings symmetrically around zero. The ADC (internal reference) is started
// by timer1 (compare match B) and samples exactly in the middle of each pulse, where
// the capacitor voltage is zero. The voltage difference between the high and the low
// side is then caused by the ESR only. The current is given by VCC and RL.
#define ESR_TRIG      8                         // timer ticks until ADC trigger
#define ESR_SH        (ESR_TRIG + 132)          // sample & hold after timer start
#define ESR_PULSE     80                        // pulse length (10us)
#define ESR_CYCLES    128                       // number of measurement cycles

// One current pulse into pin hi (lo to GND) while the ADC samples channel ch
static uint16_t TT_esrPulse(uint8_t hi, uint8_t lo, uint8_t ch) {
  uint8_t mask = RL_MSK(hi);
  T_DDR  = TP_MSK(lo);                          // low side directly to GND
  R_PORT = mask;                                // prepare current (pull-ups disabled)
  ADMUX  = (1<<REFS1) | (1<<REFS0) | ch;        // internal reference, channel
  TCCR1B = 0;
  TCNT1  = 0;
  OCR1B  = ESR_TRIG;
  TIFR1  = (1<<OCF1B);                          // clear trigger flag
  ADCSRA = (1<<ADEN) | (1<<ADATE) | (1<<ADIF) | ADC_PRESC; // auto trigger
  cli();
  TCCR1B = (1<<CS10);                           // start timer
  DLY_cycles(ESR_SH - ESR_PULSE / 2 - 4);
  R_DDR  = mask;                                // current on
  DLY_cycles(ESR_PULSE - 1);
  R_DDR  = 0;                                   // current off
  sei();
  while(!(ADCSRA & (1<<ADIF)));                 // wait for conversion
  TCCR1B = 0;
  R_PORT = 0;
  return ADC;
}

// Measure ESR (or a small resistance) between hi and lo in 0.01 Ohm
uint16_t TT_esr(uint8_t hi, uint8_t lo) {
  uint32_t sh = 0, sl = 0, vccc, esr;
  uint8_t  i, z;
  PRB_discharge();
  ADCSRB = (5<<ADTS0);                          // ADC trigger: timer1 compare match B
  ADMUX  = (1<<REFS1) | (1<<REFS0) | hi;        // internal reference
  DLY_us(200);
  // Half pulse in direction B to center the capacitor voltage around zero
  T_DDR = TP_MSK(hi); R_PORT = RL_MSK(lo);
  cli();
  R_DDR = RL_MSK(lo);
  DLY_cycles(ESR_PULSE / 2 - 1);
  R_DDR = 0;
  sei();
  R_PORT = 0;
  for(i = ESR_CYCLES; i; i--) {
    sh += TT_esrPulse(hi, lo, hi);              // A: high side
    sl += TT_esrPulse(lo, hi, hi);              // B: low side
    sl += TT_esrPulse(hi, lo, lo);              // A: low side
    sh += TT_esrPulse(lo, hi, lo);              // B: high side
  }
  ADCSRB = 0;
  ADC_init();
  PRB_off();
  // ESR = RL * (Uh - Ul) / (VCC - Uh), all voltages in ADC counts of the bandgap
  vccc = ((uint32_t)PRB_vcc << 10) / PRB_vbg;
  if(sh <= sl) return 0;
  esr = PRB_muldiv(PRB_RLH * 10, sh - sl, vccc * (2 * ESR_CYCLES) - sh);
  z = CAL_esr0[TT_pair(hi, lo)];
  esr = (esr > z) ? esr - z : 0;
  return (esr > 65000) ? 65000 : esr;
}

// ===================================================================================
// Inductance
// ===================================================================================
// The current through the coil rises with I(t) = U/R * (1 - exp(-t*R/L)). The time
// until the voltage at the current sense resistor reaches the bandgap voltage gives
// L = t * R / ln(Umax / (Umax - Uth)). Small resistances (< 24 Ohm) use the port
// resistance as current sense resistor, otherwise RL (680 Ohm) is used.
static uint32_t TT_indDir(uint8_t hi, uint8_t lo, uint32_t r) {
  uint32_t t, t2, rs, rt, umax, uth, lq;
  uint8_t  direct = (r < 240);
  PRB_off();
  if(direct) { T_DDR = TP_MSK(hi) | TP_MSK(lo); rs = PRB_riL; }
  else       { T_DDR = TP_MSK(hi); R_DDR = RL_MSK(lo); rs = PRB_RLL; }
  DLY_ms(5);                                    // no current
  rt = rs + r + PRB_riH;                        // total resistance (0.1 Ohm)
  t = PRB_chargeTime(lo, 0, TP_MSK(hi), 80, 0);
  if(t < IND_ZERO_TICKS + 8) {                  // spike from capacity? delayed start
    DLY_ms(5);
    t2 = PRB_chargeTime(lo, 0, TP_MSK(hi), 80, 1);
    if((t2 != 0xffffffff) && (t2 > t)) t = t2;
  }
  PRB_off();
  if(t == 0xffffffff) return t;
  if(t < IND_ZERO_TICKS + 8) return 0;          // below resolution: no inductance
  t -= IND_ZERO_TICKS;
  umax = PRB_muldiv(PRB_vcc, rs, rt);           // maximum voltage at sense resistor
  uth  = PRB_vbg + CAP_COMP_OFFSET;
  if(umax <= uth + uth / 16) return 0xffffffff; // threshold can not be reached
  lq = PRB_ln(umax, umax - uth);
  // L = t / F_CPU * R / ln(...) in 10nH units
  return ((uint64_t)t * rt * (65536ULL * 10000000 / F_CPU)) / lq;
}

void TT_inductance(void) {
  uint8_t  pair, a, b;
  uint32_t r, l1, l2;
  if(TT.nres != 1) return;
  pair = TT.reslist[0];
  r = TT.resval[pair];
  if(r > 21000) return;                         // resistance too high
  a = (pair == 2) ? TP2 : TP1;
  b = (pair == 0) ? TP2 : TP3;
  l1 = TT_indDir(b, a, r);
  l2 = TT_indDir(a, b, r);
  if(l2 < l1) l1 = l2;                          // smaller value of both directions
  if((l1 != 0xffffffff) && (l1 >= 1000)) {      // at least 10uH
    TT.ind.v = l1;
    TT.ind.e = -8;
  }
}

// ===================================================================================
// Reverse Current of a Diode
// ===================================================================================
// Cathode directly to VCC, anode via RH to GND (parasitic capacity is charged via RL
// first). Returns the current in nA.
uint16_t TT_reverseCurrent(uint8_t k, uint8_t a) {
  uint32_t u, last = 0xffffffff;
  uint8_t  i;
  PRB_off();
  T_PORT = TP_MSK(k); T_DDR = TP_MSK(k);        // cathode to VCC
  R_DDR = RL_MSK(a);                            // anode via RL to GND
  DLY_ms(5);
  R_DDR = RH_MSK(a);                            // anode via RH to GND
  for(i = 20; i; i--) {
    DLY_ms(20);
    u = PRB_readHR(a);
    if(u >= last) break;                        // voltage does not drop any more
    last = u;
  }
  PRB_off();
  u = PRB_muldiv(u, 1000000UL / 32, RH_VALUE);  // I = U / RH in nA
  return (u > 65535) ? 65535 : u;
}

// ===================================================================================
// Shorted Test Pins
// ===================================================================================
uint8_t TT_shorted(void) {
  uint8_t a, b, n = 0;
  for(a = TP1; a < TP3; a++) {
    for(b = a + 1; b <= TP3; b++) {
      PRB_off();
      T_DDR  = TP_MSK(b);                       // b directly to GND
      R_PORT = RL_MSK(a); R_DDR = RL_MSK(a);    // a via RL to VCC
      if(PRB_read5ms(a) < PRB_read(b) + 20) n++;
    }
  }
  PRB_off();
  return (n == 3);
}
