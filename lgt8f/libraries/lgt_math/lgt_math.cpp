#include "lgt_math.h"

int32_t lgt_dot(const int16_t *a, const int16_t *b, uint8_t n) {
  if (n == 0) return 0;
  uint8_t s = SREG; cli();
  lgt_ds_on(); lgt_ds_set_da(0);
  if (((uint16_t)a | (uint16_t)b) & 1) {
    // The 16-bit RAM view reads only even addresses: load each pair with OUT.
    do {
      LGT_DS_OUT16(0x10, *a++); LGT_DS_OUT16(0x11, *b++);
      DSIR = LGT_DS_MAC_SS;
    } while (--n);
    int32_t r = (int32_t)lgt_ds_da();
    SREG = s;
    return r;
  }
  // In 0x2100..0x28FF the RAM is seen 16 bits wide (address + 0x2000, even
  // addresses only):
  // "ldd r0, Z+2" loads [Z] into DX and adds 2 to Z; "ld r1, X+" loads [X]
  // into DY and adds 2 to X.
  const int16_t *za = (const int16_t *)((uint16_t)a + 0x2000);
  const int16_t *xb = (const int16_t *)((uint16_t)b + 0x2000);
  uint8_t op = LGT_DS_MAC_SS;
  // Two pairs per loop turn (an odd n starts with one pair).
  asm volatile(
    "   sbrs %[n], 0\n"
    "   rjmp 2f\n"
    "   ldd r0, Z+2\n"
    "   ld r1, X+\n"
    "   out %[ir], %[op]\n"
    "2: lsr %[n]\n"
    "   breq 3f\n"
    "1: ldd r0, Z+2\n"
    "   ld r1, X+\n"
    "   out %[ir], %[op]\n"
    "   ldd r0, Z+2\n"
    "   ld r1, X+\n"
    "   out %[ir], %[op]\n"
    "   dec %[n]\n"
    "   brne 1b\n"
    "3: clr r1\n"
    : "+z"(za), "+x"(xb), [n] "+r"(n)
    : [ir] "I"(_SFR_IO_ADDR(DSIR)), [op] "r"(op)
    : "r0", "memory");
  int32_t r = (int32_t)lgt_ds_da();
  SREG = s;
  return r;
}
