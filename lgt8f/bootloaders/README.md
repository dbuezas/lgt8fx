# Bootloaders

Optiboot (stk500v1, the `arduino` protocol in avrdude) for the LGT chips:

| Folder        | Make target    | Code at           |
| ------------- | -------------- | ----------------- |
| `lgt8fx8p`    | `lgt8f328p`    | 0x7400 .. 0x77FD  |
| `lgt8fx8p`    | `lgt8f328p_e`  | below the E2PROM, see "E2PROM size" |
| `lgt8fx8ps20` | `lgt8f328ps20` | 0x7400 .. 0x77FD  |
| `lgt8fx8ps20` | `lgt8f328ps20_e` | below the E2PROM, see "E2PROM size" |
| `lgt8fx8e`    | `lgt8f328d`    | 0x7400 .. 0x77FD  |
| `lgt8fx8ds20` | `lgt8f88ds20`  | 0x1C00 .. 0x1FF9  |
| `lgt8f88a`    | `lgt8f88a`     | 0x1C00 .. 0x1FF9  |

The word right after the code holds the optiboot version.

The SSOP20 bootloader is the 328P one: `lgt8fx8ps20/optiboot.c` only includes
`lgt8fx8p/optiboot.c` with `LGT_SSOP20` defined, which moves the UART to PD5 (RX) and PD6 (TX), as
the SSOP20 has no PD0/PD1.

The 328P bootloader uses 802 of its 1022 bytes (the SSOP20 one 812, the `_noread` builds 6 more).
A sketch can also start it with `jmp 0`, which sets no reset flag: the bootloader then turns off
interrupts, sets Timer 1 back to normal mode, sets up the UART again, and waits for an upload, as
after a reset. It does not undo everything: a sketch that turned off Timer 1 or the UART in PRR, ran
Timer 1 on the fast clock (TCKCSR), set another UART frame format, or (on the 328P) moved the UART
with PMX0 should undo that before the jump, or reset with the watchdog.

This bootloader has no soft UART and no LED flash on each byte: `SOFT_UART`, `LED_DATA_FLASH` and
`UART` other than 0 stop the build with an error (no committed `.hex` used them).

Only the 328P and 328P SSOP20 `.hex` files are built from the current source and tested on a board.
The other `.hex` files are older builds (from 2019) that I could not test: they do not have the
changes below (autobaud, the write protection, the vector 26 start). Build them with `make <target>`.

A flash write to the bootloader's own address or above (for example a sketch that is too big) is
refused: the bootloader replies `STK_FAILED` and avrdude stops with
`protocol expects OK byte 0x10 but got 0x11`. The bootloader stays intact, and so does a 1 KB emulated
E2PROM (it sits above the bootloader). A bigger E2PROM starts below 0x7400, so the bootloader does not
protect it from a sketch that is too big.

## E2PROM size (328P and SSOP20)

`make lgt8f328p_e` (`make lgt8f328ps20_e` for the SSOP20) builds the bootloader for the other E2PROM sizes of the Tools > E2PROM size
menu. Each one sits right below its E2PROM (which uses the top 2 KB of flash per KB) and turns the
E2PROM on with that size, so that avrdude's E2PROM writes and the write protection match:

| Target         | E2PROM | Code at          | `.hex`                      |
| -------------- | ------ | ---------------- | --------------------------- |
| `lgt8f328p_e0` | off    | 0x7C00 .. 0x7FFD | `optiboot_lgt8f328p_e0.hex` |
| `lgt8f328p`    | 1 KB   | 0x7400 .. 0x77FD | `optiboot_lgt8f328p.hex`    |
| `lgt8f328p_e2` | 2 KB   | 0x6C00 .. 0x6FFD | `optiboot_lgt8f328p_e2.hex` |
| `lgt8f328p_e4` | 4 KB   | 0x5C00 .. 0x5FFD | `optiboot_lgt8f328p_e4.hex` |
| `lgt8f328p_e8` | 8 KB   | 0x3C00 .. 0x3FFD | `optiboot_lgt8f328p_e8.hex` |

They are the same code, built with `-DBOOT_START=<address> -DE2PROM_ECCR=<ECCR value>`. Factory
boards have the 1 KB one, so the others must be burned with a programmer. All 4 are tested on a
328P board: a sketch up to the menu's maximum size uploads over serial and runs, writing the whole
E2PROM does not touch the bootloader, and the E2PROM keeps its data across uploads. The SSOP20 ones
(`optiboot_lgt8f328ps20_e0.hex` and so on) are tested on a 328P SSOP20 board by uploading a sketch
over serial.

## Where the sketch starts

These chips have no hardware boot section: they always start at address 0. So the bootloader
puts a jump to itself in the sketch's reset vector, and moves the sketch's own reset jump to another
vector, where it jumps after the upload or the timeout. In the 328P, 328P SSOP20 and 328D
bootloaders that is vector 26 (0x68), which the chip does not use (reserved in the datasheet): a
normal sketch built with this core has a `jmp` there (`main.cpp` adds vectors 26-29). The WDT vector
then keeps the sketch's own `ISR(WDT_vect)`. A sketch without a `jmp` at 0x68 (for example one built
for a plain ATmega328P, or with its own `main()`) still gets its reset jump in the WDT vector, as with
the older bootloaders. The test is one byte: 0x94 (the second byte of `jmp`) at 0x69, both at upload
and when the bootloader starts the sketch. A sketch for a plain ATmega328P whose data happens to have
0x94 at 0x69 would get 4 of its bytes overwritten. The core handles both cases, and the factory
bootloaders, which also use the WDT vector (see `__lgt_wdt_vector_fix` in `cores/lgt8f/main.cpp`).

## Baud rate

The 328P, 328P SSOP20, 328D and 88D SSOP20 bootloaders find the baud rate by themselves (autobaud):
Timer 1 measures the first byte avrdude sends (`0` = STK_GET_SYNC, or 0x1c with
`avrdude -c urclock -p lgt8f328p`), and the UART is set from that, with U2X. No `boards.txt` entry
is needed for another `-b`. Bytes that arrive while the LED flashes are kept in RAM, so avrdude's
repeated sync bytes cannot overflow the UART. A wrong measurement (noise at reset, another program
talking) only gives bad bytes; the watchdog then starts the sketch, as when no upload comes. The 88A
bootloader (4 MHz) still uses a fixed 19200 baud.

The 328P and SSOP20 bootloaders run at 32 MHz. Uploads with `-c arduino` and with `-c urclock -xbootsize=3072` (the
bootloader and the 1 KB E2PROM take the top 3 KB of flash; urclock cannot find that out by itself;
with a `_e` bootloader use 0x8000 minus its address, for example 1024 for `_e0`) work
from 1600 to 2000000 baud, except 460800 and 921600 (tested with a CH340 on a 328P LQFP48 board, 3
uploads each, 20 at 2000000, and on a 328P SSOP20 board, 5 uploads each). Below 1600, reading back a 128-byte page for verify takes longer than the
bootloader's 1 s watchdog. The UART speed comes in steps of 4 MHz / n, so the error depends on the
baud rate. Worst case for a chip whose clock is up to 1 % off (the measurement uses the chip's own
clock, so most of that cancels):

| `-b`                        | worst error |
| --------------------------- | ----------- |
| 9600, 19200, 38400          | 0.6 % or less |
| 57600                       | 0.9 %       |
| 115200                      | 1.9 %       |
| 230400                      | 3.1 %       |
| 250000, 500000, 1M, 2M      | 1.0 %       |
| 460800, 921600              | does not work |

On my board, errors up to 2.1 % worked and 3.5 % failed, so 230400 works there but may fail on
another chip. For fast uploads use 500000, 1000000 or 2000000 (if your USB adapter supports them),
and 115200 or below otherwise. Above about 250000 an upload is not faster: most of its time is the
reset and the LED flashes.

With an FT232R (FTDI) adapter on my Mac, uploads to the SSOP20 failed at random, most often when the
sketch has long runs of 0xFF bytes, and 2000000 did not work at all. The old bootloader failed in the
same way. With a CH340 on the same board, every upload worked.

## Bootloader without flash read (issue #345)

`make <target>_noread` (for example `make lgt8f328p_noread`) builds
`optiboot_<target>_noread.hex`, a bootloader that does not let avrdude read back what was
uploaded before. Only `lgt8fx8p/optiboot_lgt8f328p_noread.hex` and `lgt8fx8ps20/optiboot_lgt8f328ps20_noread.hex`
are committed (tested on a 328P board and on a 328P SSOP20 board).
`boards.txt` has no menu entry for it: burn it by hand with [this core's ISP programmer](../libraries/ISP/readme.md) (on its port;
the first command erases the chip):

```
avrdude -patmega328p -cstk500v1 -P<port> -b115200 -e -Ulock:w:0x3f:m -Uefuse:w:0xff:m -Uhfuse:w:0xff:m -Ulfuse:w:0xff:m
avrdude -patmega328p -cstk500v1 -P<port> -b115200 -Uflash:w:optiboot_lgt8f328p_noread.hex:i -Ulock:w:0x3f:m
```

(The same commands that `Burn Bootloader` runs, with the other `.hex`.)

What it does:

- Until the first flash page is written in a session, every flash read returns 0xFF.
  `avrdude -U flash:r` gives an empty dump, and `-U flash:v` alone fails.
- The first flash page write of a session erases the whole flash except the bootloader. On the 328P
  and the SSOP20 this includes the 2 pages of the 1 KB emulated E2PROM above the bootloader. So a new sketch, for
  example one written to dump the flash, cannot find the old sketch or its E2PROM data.
- Verify right after an upload, in the same avrdude run, works as usual.
- E2PROM reads return 0xFF, and E2PROM writes from avrdude (`-U eeprom:w`) are ignored.
  Sketches can still use the E2PROM.

What it does not protect:

- SWD. The chip locks its flash against SWD reads when it is powered off after SWD programming,
  but erasing only its first 1 KB unlocks it, and the rest of the flash and the E2PROM stay readable
  (see `write lock 0 0` in [the ISP readme](../libraries/ISP/readme.md)). The datasheet does not
  document the lock.
- On the 88D and 88A the E2PROM is separate data flash, and it is not erased. On the 328D the
  E2PROM pages above the bootloader may survive. Those builds are not tested on a board.

## Sketch and bootloader in one file (issue #346)

To write a sketch and the bootloader at once with a programmer, use one `.hex` that holds both.
The IDE's `*.with_bootloader.hex` does not work for this core (it held only the bootloader: both
files have code at byte 0), so `boards.txt` turns it off. Instead:

```
python3 merge_with_bootloader.py sketch.ino.hex lgt8fx8p/optiboot_lgt8f328p.hex out.hex
avrdude -patmega328p -cstk500v1 -P<port> -b115200 -e -Uflash:w:out.hex:i
```

Take `sketch.ino.hex` from the build folder ("Export Compiled Binary" in the IDE, or
`arduino-cli compile --output-dir`), and the bootloader that matches the board and the E2PROM size.
The script does what the bootloader does when it receives a sketch: byte 0 jumps to the bootloader,
and the sketch's reset jump moves to vector 26 (byte 0x68), where the bootloader starts the sketch.

`hello/hello_lgt8f328p_with_bootloader.hex` is a ready one for the 328P (32 MHz, 1 KB E2PROM): it
blinks D13 and prints "Hello World" at 9600 baud (`hello/hello.ino`). Tested on a 328P board:
written with this core's ISP programmer, it runs, and the bootloader then takes new sketches over USB.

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

All bootloaders run on the internal RC oscillator (32 MHz on the 328P, 16 MHz on the 328D/88D, the reset
clock on the 88A), so they never need a crystal. Keep `EXT_OSC=0` (the default) in
`lgt8fx8e` and `lgt8fx8ds20`. `boards.txt` burns `lgt8fx8e/optiboot_lgt8f328d_intosc.hex`; the
plain `optiboot_lgt8f328d.hex` next to it is an old external-crystal build that is 1030 bytes
long and runs past the version word (issue #118).
