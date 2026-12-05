// Tests lgt_comparator on a 32-pin LGT8F328P board with nothing connected:
// the sketch drives the comparator pins itself as digital outputs, and uses
// the internal DAC and divider. Prints each check and "PASS" or "FAIL"
// (115200 baud). D2, D6, D7, D13, A0, A6 and A7 must be free.
#include <lgt_comparator.h>
#include <avr/sleep.h>

uint8_t fails = 0;
void check(const __FlashStringHelper *what, bool ok) {
  Serial.print(ok ? F("ok   ") : F("FAIL ")); Serial.println(what);
  if (!ok) fails++;
}
void settle() { delayMicroseconds(100); }
// Drive a pin and return the comparator's output after it settles.
template <typename C> bool with(C &c, uint8_t pin, uint8_t level) {
  digitalWrite(pin, level); settle(); return c.read();
}

volatile uint16_t count0, count1;
void on0() { count0++; }
void on1() { count1++; }

void setup() {
  Serial.begin(115200);
  Serial.println(F("lgt_comparator test"));
  const uint8_t outs[] = {6, 7, 13, A0, PIN_PE1, PIN_PE3};
  for (uint8_t p : outs) pinMode(p, OUTPUT);
  pinMode(2, INPUT);
  comparatorDac(127);  // about VCC / 2

  // Inputs
  Comparator0.begin(AC_PLUS_DAC, AC0_MINUS_SHARED);
  check(F("AC0: DAC vs D7"), with(Comparator0, 7, LOW) && !with(Comparator0, 7, HIGH));
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_SHARED);
  check(F("AC1: DAC vs D7"), with(Comparator1, 7, LOW) && !with(Comparator1, 7, HIGH));
  digitalWrite(7, LOW);
  Comparator0.begin(AC_PLUS_PIN, AC0_MINUS_SHARED);
  check(F("AC0: D6 vs D7"), with(Comparator0, 6, HIGH) && !with(Comparator0, 6, LOW));
  Comparator1.begin(AC_PLUS_PIN, AC1_MINUS_SHARED);
  check(F("AC1: D13 vs D7"), with(Comparator1, 13, HIGH) && !with(Comparator1, 13, LOW));
  Comparator0.begin(AC_PLUS_SHARED, AC0_MINUS_SHARED);
  check(F("AC0: A6 vs D7"), with(Comparator0, PIN_PE1, HIGH) && !with(Comparator0, PIN_PE1, LOW));
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_PIN);
  check(F("AC1: DAC vs A7"), with(Comparator1, PIN_PE3, LOW) && !with(Comparator1, PIN_PE3, HIGH));
  analogRead(A0);  // ADMUX now selects A0
  pinMode(A0, OUTPUT);
  Comparator0.begin(AC_PLUS_DAC, AC0_MINUS_ADC_MUX);
  check(F("AC0: DAC vs ADC mux (A0)"), with(Comparator0, A0, LOW) && !with(Comparator0, A0, HIGH));

  // The differential amplifier's output (x1, its default inputs follow A0).
  DAPCR = _BV(DAPEN);
  Comparator0.begin(AC_PLUS_DAC, AC0_MINUS_DIFF_AMP);
  comparatorDac(60);
  check(F("AC0: DAC vs differential amplifier"), with(Comparator0, A0, LOW) && !with(Comparator0, A0, HIGH));
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_DIFF_AMP);
  check(F("AC1: DAC vs differential amplifier"), with(Comparator1, A0, LOW) && !with(Comparator1, A0, HIGH));
  DAPCR = 0;
  comparatorDac(127);

  // AC1 against VCC / 5: sweep the DAC up and down, with and without hysteresis.
  comparatorDivider(DIVIDER_VCC);
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_DIVIDER);
  for (uint8_t h = 0; h < 2; h++) {
    Comparator1.hysteresis(h);
    int up = -1, down = -1;
    for (int v = 0; v < 256; v++) { comparatorDac(v); settle(); if (Comparator1.read()) { up = v; break; } }
    for (int v = 255; v >= 0; v--) { comparatorDac(v); settle(); if (!Comparator1.read()) { down = v; break; } }
    Serial.print(F("     VCC/5 found at DAC up ")); Serial.print(up); Serial.print(F(", down ")); Serial.print(down);
    Serial.println(h ? F(" (hysteresis on)") : F(" (hysteresis off)"));
    check(h ? F("AC1: DAC vs VCC/5, hysteresis") : F("AC1: DAC vs VCC/5"), up >= 45 && up <= 56 && down >= 44 && down <= up);
  }
  Comparator1.hysteresis(false);
  comparatorDac(127);

  // Output to a pin: AC0 on D2.
  Comparator0.begin(AC_PLUS_DAC, AC0_MINUS_SHARED);
  Comparator0.outputToPin(true);
  digitalWrite(7, LOW); settle(); bool hi = digitalRead(2);
  digitalWrite(7, HIGH); settle(); bool lo = digitalRead(2);
  check(F("AC0 output on D2"), hi && !lo);
  Comparator0.outputToPin(false);
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_SHARED);
  Comparator1.outputToPin(true);
  pinMode(PIN_PE5, INPUT);
  digitalWrite(7, LOW); settle(); hi = digitalRead(PIN_PE5);
  digitalWrite(7, HIGH); settle(); lo = digitalRead(PIN_PE5);
  check(F("AC1 output on PE5"), hi && !lo);
  Comparator1.outputToPin(false);

  // Interrupts: the output rises when D7 goes low.
  const uint8_t modes[3] = {RISING, FALLING, CHANGE};
  const uint8_t want[3] = {3, 3, 6};
  for (uint8_t m = 0; m < 3; m++) {
    digitalWrite(7, HIGH); settle();
    count0 = count1 = 0;
    Comparator0.attachInterrupt(on0, modes[m]);
    Comparator1.attachInterrupt(on1, modes[m]);
    for (uint8_t k = 0; k < 3; k++) { digitalWrite(7, LOW); settle(); digitalWrite(7, HIGH); settle(); }
    Comparator0.detachInterrupt(); Comparator1.detachInterrupt();
    Serial.print(F("     mode ")); Serial.print(modes[m]); Serial.print(F(": AC0 ")); Serial.print(count0); Serial.print(F(", AC1 ")); Serial.println(count1);
    check(F("interrupt mode"), count0 == want[m] && count1 == want[m]);
  }
  // Polling.
  Comparator0.begin(AC_PLUS_DAC, AC0_MINUS_SHARED);
  digitalWrite(7, HIGH); settle(); Comparator0.triggered();
  bool before = Comparator0.triggered();
  digitalWrite(7, LOW); settle();
  check(F("triggered()"), !before && Comparator0.triggered() && !Comparator0.triggered());

  // Filter: 4 us pulses on D6 (PWM) against D7 low.
  digitalWrite(7, LOW);
  Comparator0.begin(AC_PLUS_PIN, AC0_MINUS_SHARED);
  uint16_t seen[4];
  const uint8_t widths[4] = {0, 32, 64, 96};
  for (uint8_t f = 0; f < 4; f++) {
    Comparator0.filter(widths[f]);
    analogWrite(6, 2);
    count0 = 0;
    Comparator0.attachInterrupt(on0, RISING);
    delay(100);
    Comparator0.detachInterrupt();
    seen[f] = count0;
    Serial.print(F("     filter ")); Serial.print(widths[f]); Serial.print(F(" us: ")); Serial.print(count0); Serial.println(F(" short pulses in 100 ms"));
  }
  check(F("filter"), seen[0] > 20 && seen[1] == 0 && seen[2] == 0 && seen[3] == 0);
  analogWrite(6, 128);  // 256 us pulses pass every filter
  Comparator0.filter(96);
  count0 = 0; Comparator0.attachInterrupt(on0, RISING); delay(100); Comparator0.detachInterrupt();
  check(F("filter 96 us passes long pulses"), count0 > 20);
  Comparator0.filter(0);

  // Wake from idle sleep (with Timer 0's millis interrupt off, only the
  // comparator can wake it).
  count0 = 0; Comparator0.attachInterrupt(on0, RISING);
  uint8_t timsk0 = TIMSK0; TIMSK0 = 0;
  Comparator0.wakeUp(true);
  Serial.flush();  // a byte still being sent would wake it too
  set_sleep_mode(SLEEP_MODE_IDLE); sleep_enable(); sleep_cpu(); sleep_disable();
  TIMSK0 = timsk0;
  Comparator0.wakeUp(false); Comparator0.detachInterrupt();
  check(F("wake from idle"), count0 >= 1);
  pinMode(6, OUTPUT); digitalWrite(6, LOW);

  // Timer 1 input capture from AC0.
  Comparator0.begin(AC_PLUS_DAC, AC0_MINUS_SHARED);
  digitalWrite(7, HIGH); settle();
  TCCR1A = 0; TCCR1B = _BV(ICES1) | _BV(CS10); TIFR1 = _BV(ICF1);
  digitalWrite(7, LOW); settle(); bool without = TIFR1 & _BV(ICF1);
  digitalWrite(7, HIGH); settle();
  Comparator0.timer1Capture(true); TIFR1 = _BV(ICF1);
  digitalWrite(7, LOW); settle(); bool with1 = TIFR1 & _BV(ICF1);
  Comparator0.timer1Capture(false);
  check(F("Timer 1 capture"), !without && with1);

  // ADC conversion started by AC1.
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_SHARED);
  digitalWrite(7, HIGH); settle(); Comparator1.triggered();
  Comparator1.triggerAdc(true); ADCSRA |= _BV(ADIF);
  delayMicroseconds(200); bool early = ADCSRA & _BV(ADIF);
  digitalWrite(7, LOW); delayMicroseconds(200); bool started = ADCSRA & _BV(ADIF);
  Comparator0.triggerAdc(false);  // AC0's: must leave AC1's on
  bool kept = ADCSRA & _BV(ADATE);
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_SHARED);  // begin() turns it off
  bool off = !(ADCSRA & _BV(ADATE));
  ADCSRA |= _BV(ADIF);
  check(F("ADC trigger"), !early && started && kept && off);

  Comparator0.end(); Comparator1.end();
  check(F("end()"), (C0SR & 0x80) && (C1SR & 0x80));
  Serial.println(fails ? F("FAIL") : F("PASS"));
}

void loop() {}
