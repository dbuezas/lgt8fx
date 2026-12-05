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
| 32/16 division | 615 | 58 | 10.6x |
| 16x16 multiplication | 35 | 39 | 0.9x |
| 16x16 signed multiplication | 46 | 41 | 1.1x |
| sum of 4 products | 203 | 88 | 2.3x |
| sum of 16 products | 692 | 142 | 4.9x |
| sum of 64 products | 2639 | 430 | 6.1x |
| sum of 64 products, array at an odd address | 2711 | 824 | 3.3x |

Division and sums of products gain the most. A single multiplication gains nothing: the LGT8F328P already multiplies 8 x 8 bits in one cycle, and the numbers vary by a few cycles from one build to the next. `lgt_mul` is there for code that mixes it with the other functions.

## Interrupts

Each function turns interrupts off while it uses the accelerator (a few cycles; `lgt_dot` about 6 cycles per pair, so about 1600 cycles for 255 pairs), so the functions can also be used in an interrupt. `lgt_div_start`/`lgt_div_result`, `lgt_divmod_start`/`lgt_divmod_result` and `lgt_mac_begin`/`lgt_mac`/`lgt_mac_result` keep a value in the accelerator between calls: while one of them runs, do not use the accelerator in an interrupt.

## Examples

- `test`: checks every function against plain C.
- `speed`: the table above.
- `fir_filter`: smooths `analogRead(A0)` with a 16-tap filter (Serial Plotter).
- `divide_in_parallel`: other code runs while the divider works.

## What I found on the chip

The datasheet (v1.0.4, "uDSC") describes the accelerator. The [Chinese edition](../../../docs/LGT8FX8P_databook_v1.0.4.ch.pdf) has the correct operation table; the English one has its bits mixed up. Things the datasheet does not say, measured on my LGT8F328P:

- The divider divides the absolute value of the dividend as a signed number, so it is wrong for dividends of 2^31 and more. `lgt_div` uses plain C for those.
- In the multiply group, bit 0 ("S") saturates the result as unsigned (a negative result becomes 0 or `0xFFFFFFFF`); signedness comes from bits 5 and 4. `lgt_math` keeps bit 0 at 0.
- The "-DX * DY" operations always give 0.
- `DX^2` without sign is wrong for DX of 0x8000 and more.
- A 16-bit `OUT` to DX, DY, AL or AH reads the high byte one cycle early: the instruction before it must not change that register. `lgt_math` puts a `nop` there.
- In the 16-bit RAM view (address + 0x2000), `ld r1, X+` loads DY and adds 2 to X, like `ldd r1, Y+2`. The view reads only even addresses: an odd one gives a wrong value, so `lgt_dot` loads arrays at odd addresses with the CPU.
