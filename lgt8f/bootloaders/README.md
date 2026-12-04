# Bootloaders

Optiboot (stk500v1, the `arduino` protocol in avrdude) for the LGT chips:

| Folder        | Make target    | Code at           |
| ------------- | -------------- | ----------------- |
| `lgt8fx8p`    | `lgt8f328p`    | 0x7400 .. 0x77FD  |
| `lgt8fx8ps20` | `lgt8f328ps20` | 0x7400 .. 0x77FD  |
| `lgt8fx8e`    | `lgt8f328d`    | 0x7400 .. 0x77FD  |
| `lgt8fx8ds20` | `lgt8f88ds20`  | 0x1C00 .. 0x1FF9  |
| `lgt8f88a`    | `lgt8f88a`     | 0x1C00 .. 0x1FF9  |

The word right after the code holds the optiboot version.

A flash write to the bootloader's own address or above (for example a sketch that is too big) is
refused: the bootloader replies `STK_FAILED` and avrdude stops with
`protocol expects OK byte 0x10 but got 0x11`. The bootloader stays intact, and so does a 1 KB emulated
E2PROM (it sits above the bootloader). A bigger E2PROM starts below 0x7400, so the bootloader does not
protect it from a sketch that is too big.

## Baud rate

The 328P, 328P SSOP20, 328D and 88D SSOP20 bootloaders find the baud rate by themselves (autobaud):
Timer 1 measures the first byte avrdude sends (`0` = STK_GET_SYNC, or 0x1c with
`avrdude -c urclock -p lgt8f328p`), and the UART is set from that, with U2X. Uploads work at any
`-b` from 9600 to 115200, with no new `boards.txt` entry. Bytes that arrive while the LED flashes
are kept in RAM, so avrdude's repeated sync bytes cannot overflow the UART. A wrong measurement
(noise at reset, another program talking) only gives bad bytes; the watchdog then starts the sketch,
as when no upload comes. The 88A bootloader (4 MHz) still uses a fixed 19200 baud.

## Building

Use the avr-gcc 7.3 that the Arduino IDE installs (`arduino:avr-gcc` 7.3.0-atmel3.6.1-arduino7):

```sh
export PATH=~/Library/Arduino15/packages/arduino/tools/avr-gcc/7.3.0-atmel3.6.1-arduino7/bin:$PATH  # macOS path
cd lgt8f/bootloaders/lgt8fx8p
make clean
make lgt8f328p
```

The build fails if the code runs into the version word.

`lgt8fx8p/optiboot_lgt8f328p.hex` is built with avr-gcc 7.3 from the current source. The other
committed `.hex` files were built long ago with WinAVR (gcc 4.3.3) and `-mshort-calls`, a flag that
gcc 4.8 and later reject. With gcc 7.3, the Makefiles now use linker relaxation plus
`-fno-move-loop-invariants -fno-tree-scev-cprop` instead, which makes the code smaller than the old
builds. Other gcc versions may produce code that does not fit or does not work; check the size
message and the disassembly (`make <target>` also writes a `.lst` file).

`make clean` also deletes the committed `.hex` files: restore them with `git checkout`.

All bootloaders run on the internal RC oscillator (16 MHz on the 328P/328D/88D, the reset
clock on the 88A), so they never need a crystal. Keep `EXT_OSC=0` (the default) in
`lgt8fx8e` and `lgt8fx8ds20`. `boards.txt` burns `lgt8fx8e/optiboot_lgt8f328d_intosc.hex`; the
plain `optiboot_lgt8f328d.hex` next to it is an old external-crystal build that is 1030 bytes
long and runs past the version word (issue #118).
