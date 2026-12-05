// lgt_math: fast integer math with the computation accelerator (uDSC) of the
// LGT8F328P (the LGT8F328D has none).
//
// The functions turn interrupts off while they use the accelerator (a few
// cycles; lgt_dot about 6 cycles per pair), so they can also be called from
// an interrupt. The split ones
// (lgt_div_start/lgt_div_result, lgt_divmod_start/lgt_divmod_result and
// lgt_mac_begin/lgt_mac/lgt_mac_result)
// keep a result in the accelerator between calls: do not use the
// accelerator from an interrupt while one of those is running.
#pragma once
#include <Arduino.h>

#if !defined(__LGT8FX8P__)
#error "lgt_math needs an LGT8F328P: the LGT8F328D has no computation accelerator"
#endif

// 16-bit OUT/IN to the accelerator registers (DX 0x10, DY 0x11, AL 0x38,
// AH 0x39, SD 0x02): the CPU moves a register pair in one instruction. The
// chip reads the high byte of a 16-bit OUT one cycle early, so the
// instruction before the OUT must not write it: hence the nop.
#define LGT_DS_OUT16(io, v) asm volatile("nop\n out %0, %A1" :: "I"(io), "r"((uint16_t)(v)))
#define LGT_DS_IN16(io, v) asm volatile("in %A0, %1" : "=r"(v) : "I"(io))

// Operations (DSIR). In the multiply group, bit 5 makes DX signed and bit 4
// DY; bit 0 there saturates the result as unsigned, so it stays 0 here.
#define LGT_DS_MUL_UU   0x44  // DA = DX * DY
#define LGT_DS_MUL_SS   0x74
#define LGT_DS_MAC_SS   0x76  // DA += DX * DY
#define LGT_DS_DIV      0xB0  // DA = DA / DY
#define LGT_DS_DIVMOD   0xB1  // DA = DA / DY, DY = DA % DY

static inline void lgt_ds_on() { DSCR = _BV(DSUEN); }
static inline uint32_t lgt_ds_da() {
  uint16_t lo, hi;
  LGT_DS_IN16(0x38, lo);
  LGT_DS_IN16(0x39, hi);
  return ((uint32_t)hi << 16) | lo;
}
static inline void lgt_ds_set_da(uint32_t v) {
  LGT_DS_OUT16(0x38, (uint16_t)v);
  LGT_DS_OUT16(0x39, (uint16_t)(v >> 16));
}
// The divider needs 8 cycles; the CPU goes on meanwhile.
static inline void lgt_ds_div_wait() { asm volatile("nop\n nop\n nop\n nop\n nop\n nop\n nop\n nop"); }

// n / d. Exact for every input: the divider is wrong for n >= 2^31 (it divides
// |n| as a signed number), so those, and d = 0, use the plain division.
static inline uint32_t lgt_div(uint32_t n, uint16_t d) {
  if ((int32_t)n < 0 || d == 0) return n / d;
  uint8_t s = SREG; cli();
  lgt_ds_on(); lgt_ds_set_da(n); LGT_DS_OUT16(0x11, d);
  DSIR = LGT_DS_DIV; lgt_ds_div_wait();
  uint32_t q = lgt_ds_da();
  SREG = s;
  return q;
}

// n / d, and the remainder in *rem.
static inline uint32_t lgt_divmod(uint32_t n, uint16_t d, uint16_t *rem) {
  if ((int32_t)n < 0 || d == 0) { *rem = n % d; return n / d; }
  uint8_t s = SREG; cli();
  lgt_ds_on(); lgt_ds_set_da(n); LGT_DS_OUT16(0x11, d);
  DSIR = LGT_DS_DIVMOD; lgt_ds_div_wait();
  uint32_t q = lgt_ds_da();
  uint16_t r; LGT_DS_IN16(0x11, r);
  SREG = s;
  *rem = r;
  return q;
}

// Start n / d and return at once; lgt_div_result() gives it. Other code can
// run in between (8 cycles are enough). n must be below 2^31 and d not 0:
// check with lgt_div_fits(), or use lgt_div().
static inline bool lgt_div_fits(uint32_t n, uint16_t d) { return (int32_t)n >= 0 && d != 0; }
static inline void lgt_div_start(uint32_t n, uint16_t d) {
  uint8_t s = SREG; cli();
  lgt_ds_on(); lgt_ds_set_da(n); LGT_DS_OUT16(0x11, d);
  DSIR = LGT_DS_DIV;
  SREG = s;
}
static inline uint32_t lgt_div_result() {
  while (!(DSCR & _BV(DSD1))) {}
  uint8_t s = SREG; cli();
  uint32_t q = lgt_ds_da();
  SREG = s;
  return q;
}
// The same with the remainder: lgt_divmod_start(n, d), other code, then
// lgt_divmod_result(&rem).
static inline void lgt_divmod_start(uint32_t n, uint16_t d) {
  uint8_t s = SREG; cli();
  lgt_ds_on(); lgt_ds_set_da(n); LGT_DS_OUT16(0x11, d);
  DSIR = LGT_DS_DIVMOD;
  SREG = s;
}
static inline uint32_t lgt_divmod_result(uint16_t *rem) {
  while (!(DSCR & _BV(DSD1))) {}
  uint8_t s = SREG; cli();
  uint32_t q = lgt_ds_da();
  uint16_t r; LGT_DS_IN16(0x11, r);
  SREG = s;
  *rem = r;
  return q;
}

// a * b, 16 x 16 -> 32 bits.
static inline uint32_t lgt_mul(uint16_t a, uint16_t b) {
  uint8_t s = SREG; cli();
  lgt_ds_on(); LGT_DS_OUT16(0x10, a); LGT_DS_OUT16(0x11, b);
  DSIR = LGT_DS_MUL_UU;
  uint32_t p = lgt_ds_da();
  SREG = s;
  return p;
}
static inline int32_t lgt_muls(int16_t a, int16_t b) {
  uint8_t s = SREG; cli();
  lgt_ds_on(); LGT_DS_OUT16(0x10, a); LGT_DS_OUT16(0x11, b);
  DSIR = LGT_DS_MUL_SS;
  int32_t p = (int32_t)lgt_ds_da();
  SREG = s;
  return p;
}

// Sum of products, one pair at a time: lgt_mac_begin(), then lgt_mac(a, b)
// for each pair, then lgt_mac_result(). Signed; the 32-bit sum wraps like
// int32_t arithmetic. lgt_mac_result16() gives it limited to -32768..32767.
static inline void lgt_mac_begin() {
  uint8_t s = SREG; cli();
  lgt_ds_on(); lgt_ds_set_da(0);
  SREG = s;
}
static inline void lgt_mac(int16_t a, int16_t b) {
  uint8_t s = SREG; cli();
  LGT_DS_OUT16(0x10, a); LGT_DS_OUT16(0x11, b);
  DSIR = LGT_DS_MAC_SS;
  SREG = s;
}
static inline int32_t lgt_mac_result() {
  uint8_t s = SREG; cli();
  int32_t r = (int32_t)lgt_ds_da();
  SREG = s;
  return r;
}
static inline int16_t lgt_mac_result16() {
  uint8_t s = SREG; cli();
  int16_t r; LGT_DS_IN16(0x02, r);
  SREG = s;
  return r;
}

// Sum of a[i] * b[i] for i < n (signed, 32-bit sum that wraps like int32_t).
// Both arrays must be in RAM. When both start at an even address, the
// accelerator reads them itself, 16 bits at a time (fastest); otherwise each
// pair is loaded by the CPU (about 2x slower).
int32_t lgt_dot(const int16_t *a, const int16_t *b, uint8_t n);
