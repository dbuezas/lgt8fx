# lgt_comparator

The LGT8F328P has two analog comparators, AC0 and AC1. A comparator tells
whether the voltage on its + input is above the one on its - input. It works
by itself, without the ADC, and it answers in less than a microsecond.

This library sets them up. Every function is inline: `read()` compiles to
two instructions on AC0 and one on AC1, and the setup functions are a few
register writes.

The library is for the LGT8F328P only. On the LGT8F328D it stops the build
with an error.

## Usage

```cpp
#include <lgt_comparator.h>

void setup() {
  // AC0: D6 against D7, as on the ATmega328P
  Comparator0.begin(AC_PLUS_PIN, AC0_MINUS_SHARED);
  bool above = Comparator0.read();         // is D6 above D7?

  // AC1: the internal DAC (a fixed voltage) against A7, no second pin needed
  comparatorDac(127);                      // about VCC / 2
  Comparator1.begin(AC_PLUS_DAC, AC1_MINUS_PIN);
  Comparator1.hysteresis(true);            // no flicker when A7 is close to VCC / 2
  Comparator1.attachInterrupt(crossed, RISING);
}

void crossed() { /* A7 went below VCC / 2 */ }
```

## Inputs

On the 32-pin boards (Nano style):

| | AC0 | AC1 |
|---|---|---|
| `AC_PLUS_PIN` | D6 | D13 |
| `AC_PLUS_SHARED` | A6 | A6 |
| `AC_PLUS_DAC` | internal DAC | internal DAC |
| `..._MINUS_SHARED` | D7 | D7 |
| own - pin | | `AC1_MINUS_PIN`: A7 |
| `..._MINUS_DIFF_AMP` | differential amplifier | differential amplifier |
| other | `AC0_MINUS_ADC_MUX`: the ADC input that `analogRead()` used last | `AC1_MINUS_DIVIDER`: 1/5 of a voltage |

- `comparatorDac(level, ref)` sets the DAC to `ref * (level + 1) / 256`.
  `ref` is `DAC_REF_VCC` (default), `DAC_REF_AVREF` or `DAC_REF_INTERNAL`
  (the reference that `analogReference(INTERNAL1V024)`, `INTERNAL2V048` or
  `INTERNAL4V096` turned on). `analogReference()` also changes the DAC's
  reference: call `comparatorDac()` after it.
- `comparatorDivider(source)` picks what `AC1_MINUS_DIVIDER` divides by 5:
  `DIVIDER_VCC`, `DIVIDER_AVREF`, `DIVIDER_A0`, `DIVIDER_A1`, `DIVIDER_A4` or
  `DIVIDER_A5`. `analogRead()` turns the divider off: call it again after.
- The differential amplifier is not set up by this library: write `DAPCR`
  yourself (datasheet, ADC chapter).

## Functions

For `Comparator0` and `Comparator1`:

| Function | What it does |
|---|---|
| `begin(plus, minus)` | Turn on with these inputs. Its interrupt, Timer 1 capture and ADC trigger are off. |
| `end()` | Turn off (saves power). |
| `read()` | `true` when + is above -. |
| `hysteresis(on)` | The output changes only when the inputs are some mV apart. |
| `filter(us)` | The output changes only after it was stable for 32, 64 or 96 µs. 0 turns it off. |
| `outputToPin(on)` | Drive the output to a pin: AC0 to D2, AC1 to PE5. |
| `attachInterrupt(f, mode)` | Call `f` on `RISING`, `FALLING` or `CHANGE` of the output. |
| `detachInterrupt()` | Stop calling it. |
| `enableInterrupt(mode)` | Interrupt without a callback: write `ISR(ANALOG_COMP_0_vect)` or `ISR(ANALOG_COMP_1_vect)` yourself. It skips the call through a function pointer. |
| `triggered()` | Without an interrupt: `true` once after the output changed (as set by the interrupt mode). |
| `timer1Capture(on)` | The output starts a Timer 1 input capture, instead of pin D8: the exact time of a crossing. |
| `triggerAdc(on)` | Each change starts an ADC conversion. Clear the flag between two changes, with an interrupt or `triggered()`. Only one comparator can do it at a time. |
| `wakeUp(on)` | A change wakes the chip from sleep. |

## Examples

- `supply_voltage`: measures VCC without the ADC (VCC / 5 against the DAC
  on the 1.024 V reference), and warns when it is low. On USB it prints
  `VCC: 4.82 V`.
- `test`: checks everything on the board, with nothing connected (the
  sketch drives the pins itself). It prints `PASS`.

## Where the datasheet is wrong

I measured these on the chip; the library uses the measured values.

- **AC1's + pins are swapped.** The `C1XR` bit that selects the pin gives
  A6 when 0 and D13 when 1.
- **With the DAC on AC1's + input, that bit must be 0.** With 1, AC1
  compares wrong.
- **AC1's - options 2 and 3 are swapped.** `ADCSRB` value 2 is the
  differential amplifier, 3 is the 1/5 divider.
- **The `ACTS` bit of `ADCSRB` is inverted.** 1 makes AC0 start the ADC,
  0 makes AC1 start it.

Tested: everything in the table above, except `wakeUp()` from the deeper
sleep modes (the test can only make a change while it runs, so it checks
idle sleep).
