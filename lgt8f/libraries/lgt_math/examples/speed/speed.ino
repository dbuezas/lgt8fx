// Compares lgt_math with plain C: CPU cycles per operation, counted with
// Timer 1, loop and function call included (115200 baud).
#include <lgt_math.h>

#define N 64
uint32_t nums[N]; uint16_t dens[N];
// aligned(2): lgt_dot is fastest with arrays at even addresses.
int16_t A[N] __attribute__((aligned(2))), B[N] __attribute__((aligned(2)));
uint8_t oddBuf[2 * N + 1];
volatile uint32_t sink;

void report(const __FlashStringHelper *what, uint16_t plain, uint16_t fast) {
  Serial.print(what); Serial.print(F(": plain C ")); Serial.print(plain);
  Serial.print(F(", lgt_math ")); Serial.print(fast);
  Serial.print(F(" cycles (")); Serial.print((float)plain / fast, 1); Serial.println(F("x)"));
}

__attribute__((noinline)) int32_t dot_c(const int16_t *a, const int16_t *b, uint8_t n) {
  int32_t s = 0;
  for (uint8_t i = 0; i < n; i++) s += (int32_t)a[i] * b[i];
  return s;
}

void setup() {
  Serial.begin(115200);
  uint32_t r = 1;
  for (uint8_t i = 0; i < N; i++) {
    r = r * 1103515245UL + 12345;
    nums[i] = r >> 1; dens[i] = (r >> 7) | 1; A[i] = r >> 9; B[i] = r >> 17;
  }
  TCCR1A = 0; TCCR1B = 1;  // Timer 1 counts CPU cycles
  uint16_t t1, t2; uint32_t s;

  TCNT1 = 0; s = 0; for (uint8_t i = 0; i < N; i++) s += nums[i] / dens[i]; t1 = TCNT1; sink = s;
  TCNT1 = 0; s = 0; for (uint8_t i = 0; i < N; i++) s += lgt_div(nums[i], dens[i]); t2 = TCNT1; sink = s;
  report(F("32/16 division"), t1 / N, t2 / N);

  TCNT1 = 0; s = 0; for (uint8_t i = 0; i < N; i++) s += (uint32_t)(uint16_t)A[i] * (uint16_t)B[i]; t1 = TCNT1; sink = s;
  TCNT1 = 0; s = 0; for (uint8_t i = 0; i < N; i++) s += lgt_mul(A[i], B[i]); t2 = TCNT1; sink = s;
  report(F("16x16 multiplication"), t1 / N, t2 / N);

  TCNT1 = 0; s = 0; for (uint8_t i = 0; i < N; i++) s += (int32_t)A[i] * B[i]; t1 = TCNT1; sink = s;
  TCNT1 = 0; s = 0; for (uint8_t i = 0; i < N; i++) s += lgt_muls(A[i], B[i]); t2 = TCNT1; sink = s;
  report(F("16x16 signed multiplication"), t1 / N, t2 / N);

  // A loop that computes each pair, then adds its product: the sum stays in
  // the accelerator's accumulator.
  int32_t c = 0;
  TCNT1 = 0; for (uint8_t i = 0; i < N; i++) { int16_t x = A[i] + 3, y = B[i] >> 1; c += (int32_t)x * y; } t1 = TCNT1; sink = c;
  TCNT1 = 0; lgt_mac_begin(); for (uint8_t i = 0; i < N; i++) { int16_t x = A[i] + 3, y = B[i] >> 1; lgt_mac(x, y); } sink = lgt_mac_result(); t2 = TCNT1;
  report(F("multiply-add, one pair at a time"), t1 / N, t2 / N);

  const uint8_t sizes[] = {4, 16, 64};
  for (uint8_t n : sizes) {
    TCNT1 = 0; sink = dot_c(A, B, n); t1 = TCNT1;
    TCNT1 = 0; sink = lgt_dot(A, B, n); t2 = TCNT1;
    Serial.print(F("sum of ")); Serial.print(n); Serial.print(' ');
    report(F("products"), t1, t2);
  }
  int16_t *odd = (int16_t *)(oddBuf + 1);
  memcpy(odd, A, sizeof(A));
  TCNT1 = 0; sink = dot_c(odd, B, N); t1 = TCNT1;
  TCNT1 = 0; sink = lgt_dot(odd, B, N); t2 = TCNT1;
  report(F("sum of 64 products, odd address"), t1, t2);
}

void loop() {}
