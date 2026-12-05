// Checks every lgt_math function against plain C, with edge cases and
// random values. Prints "PASS" or the first failures (115200 baud).
#include <lgt_math.h>

uint32_t seed = 1;
uint32_t rnd() { seed = seed * 1103515245UL + 12345; return seed ^ (seed >> 16); }
uint16_t fails = 0;

void fail(const __FlashStringHelper *what, uint32_t a, uint32_t b, uint32_t got, uint32_t want) {
  if (++fails > 10) return;
  Serial.print(F("FAIL ")); Serial.print(what); Serial.print(' ');
  Serial.print(a, HEX); Serial.print(' '); Serial.print(b, HEX);
  Serial.print(F(" got ")); Serial.print(got, HEX); Serial.print(F(" want ")); Serial.println(want, HEX);
}

void checkDiv(uint32_t n, uint16_t d) {
  if (d == 0) return;
  uint16_t r;
  uint32_t q = lgt_div(n, d);
  if (q != n / d) fail(F("div"), n, d, q, n / d);
  q = lgt_divmod(n, d, &r);
  if (q != n / d || r != n % d) fail(F("divmod"), n, d, q, n / d);
  if (lgt_div_fits(n, d)) {
    lgt_div_start(n, d);
    q = lgt_div_result();  // at once: must wait for the divider
    if (q != n / d) fail(F("div_start"), n, d, q, n / d);
    lgt_divmod_start(n, d);
    q = lgt_divmod_result(&r);
    if (q != n / d || r != n % d) fail(F("divmod_start"), n, d, q, n / d);
  }
}

void checkMul(uint16_t a, uint16_t b) {
  uint32_t p = lgt_mul(a, b);
  if (p != (uint32_t)a * b) fail(F("mul"), a, b, p, (uint32_t)a * b);
  int32_t ps = lgt_muls((int16_t)a, (int16_t)b), want = (int32_t)(int16_t)a * (int16_t)b;
  if (ps != want) fail(F("muls"), a, b, ps, want);
}

// One spare byte each, to test arrays that start at an odd address too.
uint8_t bufA[2 * 255 + 1], bufB[2 * 255 + 1];

void setup() {
  Serial.begin(115200);
  Serial.println(F("lgt_math test"));
  // Edge cases.
  const uint32_t ns[] = {0, 1, 7, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF};
  const uint16_t ds[] = {1, 2, 3, 7, 0x7FFF, 0x8000, 0xFFFF};
  for (uint32_t n : ns) for (uint16_t d : ds) checkDiv(n, d);
  const uint16_t ms[] = {0, 1, 0x7FFF, 0x8000, 0xFFFF, 12345};
  for (uint16_t a : ms) for (uint16_t b : ms) checkMul(a, b);
  // Random values.
  for (uint16_t i = 0; i < 5000; i++) {
    checkDiv(rnd(), rnd());
    checkDiv(rnd() >> (rnd() & 31), rnd() >> (rnd() & 15));
    checkMul(rnd(), rnd());
  }
  // Sums of products, against int32_t arithmetic (which wraps the same way),
  // with every combination of even and odd array addresses.
  for (uint16_t i = 0; i < 400; i++) {
    uint8_t n = i < 4 ? 255 : rnd() % 65;
    int16_t *A = (int16_t *)(bufA + (i & 1)), *B = (int16_t *)(bufB + ((i >> 1) & 1));
    for (uint8_t k = 0; k < n; k++) { A[k] = rnd(); B[k] = rnd(); }
    uint32_t want = 0;
    for (uint8_t k = 0; k < n; k++) want += (uint32_t)((int32_t)A[k] * B[k]);
    int32_t got = lgt_dot(A, B, n);
    if ((uint32_t)got != want) fail(F("dot"), n, (uint16_t)A, got, want);
    lgt_mac_begin();
    for (uint8_t k = 0; k < n; k++) lgt_mac(A[k], B[k]);
    got = lgt_mac_result();
    if ((uint32_t)got != want) fail(F("mac"), n, 0, got, want);
    int32_t w = (int32_t)want;
    int16_t want16 = w > 32767 ? 32767 : w < -32768 ? -32768 : w;
    if (lgt_mac_result16() != want16) fail(F("mac16"), n, 0, lgt_mac_result16(), want16);
  }
  Serial.println(fails ? F("FAIL") : F("PASS"));
}

void loop() {}
