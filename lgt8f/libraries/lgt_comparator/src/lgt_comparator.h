// lgt_comparator: the two analog comparators (AC0, AC1) of the LGT8F328P.
//
// A comparator tells whether its + input is above its - input, by itself,
// without the ADC. It can raise an interrupt when that changes, drive a pin,
// start a Timer 1 input capture or an ADC conversion, and wake the chip.
//
//   Comparator0.begin(AC_PLUS_DAC, AC0_MINUS_SHARED);
//   if (Comparator0.read()) ...
//
// Every function is inline and compiles to a few register writes.
#pragma once
#include <Arduino.h>

#if !defined(__LGT8FX8P__)
#error "lgt_comparator is for the LGT8F328P (the LGT8F328D comparators differ)"
#endif

// + input (both comparators). On the 32-pin boards:
enum AcPlus : uint8_t {
  AC_PLUS_PIN = 0,     // own pin: AC0 D6, AC1 D13
  AC_PLUS_SHARED = 1,  // ACXP, shared by both: A6 (PE1)
  AC_PLUS_DAC = 2,     // the internal 8-bit DAC: see comparatorDac()
};
// - input of AC0.
enum Ac0Minus : uint8_t {
  AC0_MINUS_SHARED = 0,    // ACXN, shared by both: D7
  AC0_MINUS_ADC_MUX = 1,   // the ADC input that ADMUX selects (analogRead changes it)
  AC0_MINUS_DIFF_AMP = 2,  // the differential amplifier's output
};
// - input of AC1.
enum Ac1Minus : uint8_t {
  AC1_MINUS_SHARED = 0,    // ACXN, shared by both: D7
  AC1_MINUS_PIN = 1,       // own pin: A7 (PE3)
  AC1_MINUS_DIFF_AMP = 2,  // the differential amplifier's output
  AC1_MINUS_DIVIDER = 3,   // 1/5 of a voltage: see comparatorDivider()
};
// The datasheet swaps AC1's options 2 and 3, AC1's + pins, and the ACTS bit
// (see triggerAdc()). The values here are the ones measured on the chip.

// The internal DAC as a reference for AC_PLUS_DAC: level 0..255 gives
// ref * (level + 1) / 256. It does not drive the DAC pin (D4).
// analogReference() also sets the DAC reference: call this after it.
enum AcDacRef : uint8_t { DAC_REF_VCC = 0, DAC_REF_AVREF = 1, DAC_REF_INTERNAL = 2 };
static inline void comparatorDac(uint8_t level, AcDacRef ref = DAC_REF_VCC) {
  DALR = level;
  DACON = _BV(3) | ref;  // DACEN, reference; DAOE off
}

// The voltage that AC1_MINUS_DIVIDER divides by 5. analogRead() turns the
// divider off (except when it reads the internal channels): call this again
// after an analogRead().
enum AcDividerSource : uint8_t {
  DIVIDER_A0 = 1, DIVIDER_A1 = 2, DIVIDER_A4 = 3, DIVIDER_A5 = 4,
  DIVIDER_AVREF = 5, DIVIDER_VCC = 6,
};
static inline void comparatorDivider(AcDividerSource source) {
  ADCSRD = (ADCSRD & 0xf8) | source;
}

// Interrupt callbacks: defined in their own files, so that a sketch that
// writes its own ISR(ANALOG_COMP_0_vect) does not link the library's one.
extern void (*lgt_ac0_callback)();
extern void (*lgt_ac1_callback)();

template <uint8_t N> struct LgtAcRegs;
template <> struct LgtAcRegs<0> {
  static volatile uint8_t &sr() { return C0SR; }
  static volatile uint8_t &xr() { return C0XR; }
  static void setCallback(void (*f)()) { lgt_ac0_callback = f; }
};
template <> struct LgtAcRegs<1> {
  static volatile uint8_t &sr() { return C1SR; }
  static volatile uint8_t &xr() { return C1XR; }
  static void setCallback(void (*f)()) { lgt_ac1_callback = f; }
};

template <uint8_t N, typename Minus>
class LgtComparator {
  typedef LgtAcRegs<N> R;
  // CnSR bits
  static const uint8_t D = 7, BG = 6, O = 5, I = 4, IE = 3, IC = 2;
  // CnXR bits
  static const uint8_t OE = 6, HYSE = 5, PS0 = 4, WKE = 3, FEN = 2;
  // Read-modify-write of CnSR without clearing the interrupt flag (it is
  // cleared by writing a 1).
  static void srSet(uint8_t mask, uint8_t value) { R::sr() = (R::sr() & ~(mask | _BV(I))) | value; }
  static void xrBit(uint8_t bit, bool on) { if (on) R::xr() |= _BV(bit); else R::xr() &= ~_BV(bit); }
  // ADTS = 1 (comparator) and ACTS selects this one. ACTS: 1 selects AC0,
  // 0 selects AC1 (the datasheet says the opposite).
  static const uint8_t adcTrigger = (N ? 0 : _BV(3)) | 1;
  static bool adcTriggerIsMine() { return (ADCSRA & _BV(ADATE)) && (ADCSRB & 0x0f) == adcTrigger; }

 public:
  // Turn the comparator on with these inputs. Interrupt, Timer 1 capture
  // and its ADC trigger are off; hysteresis, filter, output pin and wake-up keep
  // their setting (all off after reset).
  void begin(AcPlus plus, Minus minus) {
    const uint8_t shift = N ? 4 : 6;
    ADCSRB = (ADCSRB & ~(3 << shift)) | ((uint8_t)minus << shift);
    // PS0 picks the pin. AC1's pins are swapped (0 = A6, 1 = D13). With the
    // DAC, PS0 must be 0: with 1, AC1 compares wrong.
    xrBit(PS0, plus == (N ? AC_PLUS_PIN : AC_PLUS_SHARED));
    R::sr() = ((plus & 2) ? _BV(BG) : 0) | _BV(I);  // on, flag cleared
    triggerAdc(false);
  }
  // Turn it off (saves power).
  void end() { R::sr() = _BV(D) | _BV(I); }

  // true when + is above -.
  bool read() { return R::sr() & _BV(O); }

  // Hysteresis: the output changes only when the inputs are some mV apart,
  // so it does not flicker when they are close.
  void hysteresis(bool on) { xrBit(HYSE, on); }
  // Digital filter: the output changes only after it was stable for 32, 64
  // or 96 us (other values round down; 0 turns it off).
  void filter(uint8_t us) {
    uint8_t fs = us >= 96 ? 3 : us >= 64 ? 2 : us >= 32 ? 1 : 0;
    R::xr() = (R::xr() & ~(_BV(FEN) | 3)) | (fs ? (_BV(FEN) | fs) : 0);
  }
  // Drive the output to a pin: AC0 to D2, AC1 to PE5.
  void outputToPin(bool on) { xrBit(OE, on); }
  // Let a change of the output wake the chip from sleep.
  void wakeUp(bool on) { xrBit(WKE, on); }
  // Make the output the Timer 1 input capture source (instead of ICP1, D8).
  void timer1Capture(bool on) { srSet(_BV(IC), on ? _BV(IC) : 0); }

  // Interrupt on RISING, FALLING or CHANGE of the output. With
  // attachInterrupt() the library's ISR calls the function; with
  // enableInterrupt() write ISR(ANALOG_COMP_0_vect) or ISR(ANALOG_COMP_1_vect)
  // yourself (faster).
  void attachInterrupt(void (*f)(), uint8_t mode) { R::setCallback(f); enableInterrupt(mode); }
  void detachInterrupt() { disableInterrupt(); }
  void enableInterrupt(uint8_t mode) {
    uint8_t is = mode == RISING ? 3 : mode == FALLING ? 2 : 0;
    srSet(_BV(IE) | 3, is);
    R::sr() |= _BV(I);   // clear a flag set while the mode changed
    srSet(_BV(IE), _BV(IE));
  }
  void disableInterrupt() { srSet(_BV(IE), 0); }

  // Without an interrupt: true once after the output changed as set by
  // enableInterrupt()'s mode (CHANGE after begin()).
  bool triggered() {
    if (!(R::sr() & _BV(I))) return false;
    R::sr() |= _BV(I);
    return true;
  }

  // Start an ADC conversion on each change (as set by the interrupt mode).
  // The ADC starts on the interrupt flag: it must be cleared between two
  // changes, by an interrupt or by triggered().
  // Turning it off leaves a trigger from the other comparator or a timer alone.
  void triggerAdc(bool on) {
    if (on) {
      ADCSRB = (ADCSRB & ~0x0f) | adcTrigger;
      ADCSRA |= _BV(ADATE);
    } else if (adcTriggerIsMine()) {
      ADCSRA &= ~_BV(ADATE);
    }
  }
};

static LgtComparator<0, Ac0Minus> Comparator0 __attribute__((unused));
static LgtComparator<1, Ac1Minus> Comparator1 __attribute__((unused));
