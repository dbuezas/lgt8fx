# lgt_math

Fast integer math with the computation accelerator (uDSC) of the LGT8F328P: a small unit next to the CPU that multiplies, divides and adds up products by itself. The LGT8F328D has no accelerator, and the library does not build for it.

```cpp
#include <lgt_math.h>

uint32_t q = lgt_div(1000000, 7);          // 1000000 / 7
uint16_t r;
q = lgt_divmod(1000000, 7, &r);            // quotient, and the remainder in r
uint32_t p = lgt_mul(40000, 50000);        // 16 x 16 -> 32 bits
int32_t ps = lgt_muls(-300, 200);          // signed
int32_t s = lgt_dot(weights, samples, 16); // weights[0]*samples[0] + ... (int16_t arrays in RAM)
                                           // fastest when both start at an even address

lgt_mac_begin();                           // the same, one pair at a time
lgt_mac(a, b);
int32_t sum = lgt_mac_result();            // or lgt_mac_result16(): limited to -32768..32767

lgt_div_start(n, d);                       // start a division (n below 2^31, d not 0: lgt_div_fits(n, d))
// ... other code runs meanwhile ...
q = lgt_div_result();
lgt_divmod_start(n, d);                    // the same with the remainder
q = lgt_divmod_result(&r);
```

## Working in parallel

The divider needs 8 CPU cycles, and the CPU does not have to wait for it: `lgt_div_start()` (or `lgt_divmod_start()`) starts a division and returns at once, any code runs meanwhile, and `lgt_div_result()` (or `lgt_divmod_result()`) takes the result (it waits only if the 8 cycles have not passed yet). See the `divide_in_parallel` example.

The other operations need no start/result pair: multiplication and multiply-add finish in one cycle, so the result is ready at the next instruction. In `lgt_dot` the CPU itself feeds the accelerator, so it is busy until the end.

Results are the same as with plain C (`n / d`, `(int32_t)a * b`, an `int32_t` sum that wraps on overflow). The `test` example checks this.

## Speed

CPU cycles per operation, measured on an LGT8F328P with the `speed` example (loop and function call included; at 32 MHz, 32 cycles are 1 µs):

| | plain C | lgt_math | |
|---|---:|---:|---:|
| 32/16 division | 615 | 55 | 11.2x |
| 16x16 multiplication | 35 | 34 | 1.0x |
| 16x16 signed multiplication | 44 | 31 | 1.4x |
| multiply-add, one pair at a time (`lgt_mac`) | 48 | 23 | 2.1x |
| sum of 4 products (`lgt_dot`) | 203 | 79 | 2.6x |
| sum of 16 products | 692 | 133 | 5.2x |
| sum of 64 products | 2639 | 421 | 6.3x |
| sum of 64 products, array at an odd address | 2711 | 820 | 3.3x |

Division and sums of products gain the most. A single multiplication gains nothing (the numbers vary by a few cycles from one build to the next): see below.

## The accumulator: why a single multiplication gains nothing

The accelerator multiplies in one cycle, but a single `lgt_mul` also has to load both numbers into it and read the 32-bit result back: about as long as the CPU takes, since the LGT8F328P multiplies 8 x 8 bits in one cycle too.

The gain comes when the result stays inside. The accelerator has a 32-bit accumulator: `lgt_mac(a, b)` adds `a * b` to it, and nothing is read back until `lgt_mac_result()`. The CPU does not do the 32-bit additions. That is what the unit is made for: filters, controllers (PID), audio and other signal processing, where most of the work is "multiply and add", many times in a row.

- Pairs in two arrays: `lgt_dot(a, b, n)` (fastest: the accelerator reads the arrays itself).
- Pairs computed on the fly: `lgt_mac_begin()`, `lgt_mac(a, b)` for each pair, `lgt_mac_result()`.

```cpp
// Sum of squares of 256 samples (the noise of a signal, its energy, an RMS value):
lgt_mac_begin();
for (uint16_t i = 0; i < 256; i++) {
  int16_t x = analogRead(A0);
  lgt_mac(x, x);                       // sum += x * x
}
uint32_t sumOfSquares = lgt_mac_result();

// A PID controller: three products in one sum (gains in 1/256 units).
lgt_mac_begin();
lgt_mac(Kp, error);
lgt_mac(Ki, integral);
lgt_mac(Kd, error - lastError);
int16_t output = lgt_mac_result() / 256;
```

The `accumulator` example runs both. The sum is 32 bits and wraps like `int32_t`; `lgt_mac_result16()` gives it limited to -32768..32767 instead (for 16-bit audio, for example).

The multiplication itself needs no start/result pair: it is done in one cycle (see "Working in parallel" for the division, which takes 8).

## Interrupts

**Careful when you use the accelerator in an interrupt.** The functions do not turn interrupts off: that would cost 3-4 cycles on every call. The accelerator has one set of registers, so if an interrupt uses it while the main code is in the middle of an operation, the main code gets a wrong result. That includes the split ones, which keep a value in the accelerator between calls (`lgt_div_start`/`lgt_div_result`, `lgt_divmod_start`/`lgt_divmod_result`, `lgt_mac_begin`/`lgt_mac`/`lgt_mac_result`).

- Use the accelerator only in interrupts, or only outside them: nothing to do.
- Use it in both: turn interrupts off around the calls in the main code:

```cpp
noInterrupts();
uint32_t q = lgt_div(n, d);
interrupts();
```

## Examples

- `test`: checks every function against plain C.
- `speed`: the table above.
- `fir_filter`: smooths `analogRead(A0)` with a 16-tap filter (Serial Plotter).
- `accumulator`: the noise of A0 (standard deviation) from a sum of squares, and a PID controller, with `lgt_mac`.
- `divide_in_parallel`: other code runs while the divider works.

## What I found on the chip

The datasheet (v1.0.4, "uDSC") describes the accelerator. The [Chinese edition](../../../docs/LGT8FX8P_databook_v1.0.4.ch.pdf) has the correct operation table; the English one has its bits mixed up. Things the datasheet does not say, measured on my LGT8F328P:

- The divider divides the absolute value of the dividend as a signed number, so it is wrong for dividends of 2^31 and more. `lgt_div` uses plain C for those.
- In the multiply group, bit 0 ("S") saturates the result as unsigned (a negative result becomes 0 or `0xFFFFFFFF`); signedness comes from bits 5 and 4. `lgt_math` keeps bit 0 at 0.
- The "-DX * DY" operations always give 0.
- `DX^2` without sign is wrong for DX of 0x8000 and more.
- A 16-bit `OUT` to DX, DY, AL or AH reads the high byte one cycle early: the instruction before it must not change that register. `lgt_math` puts a `nop` there.
- In the 16-bit RAM view (address + 0x2000), `ld r1, X+` loads DY and adds 2 to X, like `ldd r1, Y+2`. The view reads only even addresses: an odd one gives a wrong value, so `lgt_dot` loads arrays at odd addresses with the CPU.
