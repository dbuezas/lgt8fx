# ISP

The ISP sketch of this core turns an LGT8F328P board (or an ATmega328P Arduino) into a programmer for other LGT8F328P boards. The programmer talks to the target through its debug pins (SWD and SWC) and acts like an "AVR ISP" (STK500) to the Arduino IDE and avrdude.

Use it to:
- burn a bootloader (`Tools`/`Burn Bootloader`), for example the new bootloaders of this core or a different E2PROM size;
- upload a sketch without a bootloader (`Sketch`/`Upload Using Programmer`);
- bring back a board that no longer takes serial uploads.

Use the sketch that comes with this core: `File`/`Examples`/`ISP`/`ISP`.

It started as LarduinoISP, then brother_yan's [LGTISP](https://github.com/brother-yan/LGTISP) (see [Credits](#credits)), and was called LarduinoISP in this core until December 2026. What is new in this version:
- It works with the default menus: it drives the serial port itself, with a 255-byte receive buffer. The old sketch needed a 250-byte `Serial buffers` setting, or it lost half of the first page.
- Connecting to a locked target no longer erases it: only a write does (avrdude's chip erase, or the first flash page). Reading erases nothing.
- avrdude terminal commands to read a target and to unlock it by erasing only its first 1 KB (see [below](#read-a-target-with-the-avrdude-terminal)).
- E2PROM writes are refused, instead of being accepted and lost. (avrdude 8 answers a write that does not read back with a chip erase.)
- It refuses a page that does not fit its buffer, instead of overflowing it.
- This readme: wiring, other pins, recovery of a board that does not answer, and what avrdude prints.

## Make the programmer

You need a second board: an LGT8F328P board, or an Arduino with an ATmega328P (Uno, Nano).

1. Open `File`/`Examples`/`ISP`/`ISP` and upload it to that board like any other sketch. The default menu settings are fine: the sketch drives the serial port itself, with its own receive buffer (255 bytes). (Older versions needed a 250-byte `Serial buffers` setting.) For an ATmega328P Arduino, select that board (e.g. `Arduino Nano`) when you upload the sketch; it runs the same, at 16 MHz. I tested an LGT nano and an ATmega328P Nano as programmers.
2. Put a capacitor (about 10 µF; minus side to `GND`) between `RESET` and `GND` of the programmer board. Without it, the IDE resets the programmer when it opens the port, and its bootloader gets the data meant for the target. Remove the capacitor when you want to upload a new sketch to the programmer board itself.

## Wiring

| Programmer | | Target |
|:-:|:-:|:-:|
| D13 | → | SWC |
| D12 | → | SWD |
| D10 | → | RST |
| 5V (VCC) | → | 5V (VCC) |
| GND | → | GND |

If the target has its own USB power, leave out the `VCC` wire. Both boards must run at the same voltage: a 5 V programmer must not drive a target that runs at 3.3 V.

Optional status LEDs on the programmer (each with a resistor): D9 heartbeat, D8 error, D7 programming.

### Other pins
The pins are set at the top of `swd_lgt8fx8p.h` (`SWDIF_*`: one port, a bit each for SWC and SWD) and by `RESET` in `ISP.ino`. For example, I use A3 (SWC), A5 (SWD) and A4 (RST), so that one straight cable header with `5V`, `RESET` and `GND` (and the capacitor) fits next to them on the programmer:

```
#define SWDIF_PIN   PINC
#define SWDIF_DIR   DDRC
#define SWDIF_PORT  PORTC
#define SWDIF_CLK   (1 << 3)  // PC3 = A3
#define SWDIF_DAT   (1 << 5)  // PC5 = A5
```
and `#define RESET A4` in `ISP.ino` (`SWDIF_RSTN` in the header is not used).

### If the programmer does not answer
Some purple LQFP32 boards do not work as programmers: `not in sync`, or signature `0x000000` (seen with both CH9340C and CH340C USB chips; on some CH9340C boards, lifting pin 8 of that chip fixed it, see [#312](https://github.com/dbuezas/lgt8fx/issues/312)). Use another board as programmer.

## Burn a bootloader

1. Select the target board and its options in `Tools`. `Variant` and `E2PROM size` pick the bootloader file: get them right.
2. `Tools`/`Programmer`/`AVR ISP`.
3. `Tools`/`Burn Bootloader`.

The target now takes sketches over serial again.

## Upload a sketch through the programmer

1. Select the target board and its options in `Tools`.
2. `Tools`/`Programmer`/`AVR ISP`.
3. `Sketch`/`Upload Using Programmer` (or hold Shift and click Upload).

This erases the bootloader: serial uploads stop working on that board until you burn the bootloader again. To write a sketch and the bootloader at once, see "Sketch and bootloader in one file" in [the bootloaders readme](../../bootloaders/README.md).

## Every write erases the whole chip
Before the first write, the programmer erases the whole chip over SWD (when avrdude asks for a chip erase, which it does by default before writing flash, or else before the first flash page). So every write through the programmer first erases the whole flash: the bootloader, the old sketch and the E2PROM data (the E2PROM is emulated in flash). Connecting to the target, or only reading from it, erases nothing.

## Read a target with the avrdude terminal
`avrdude -patmega328p -cstk500v1 -P<port> -b115200 -t` opens avrdude's terminal (commands from [SuperUserNameMan's fork](https://github.com/SuperUserNameMan/LGTISP)):
- `dump lock`: `0x3e` means the flash is locked (read protected), `0x3f` unlocked. A chip locks itself when it is powered off after it was programmed through SWD.
- `dump flash 0 512`, `dump eeprom 0 1024`: only show real data when the chip is unlocked. `dump eeprom` shows the newest copy of the last 1 KB of the emulated E2PROM; for a larger E2PROM, find the other pages with `dump flash` (each 1 KB page has two copies at the end of the flash).
- `write lock 0 0`: unlocks a locked chip by erasing only the first 1 KB of its flash (found by brother_yan); the rest of the flash and the E2PROM stay readable. The target then needs a new bootloader or sketch. avrdude then reports a write error, because the lock byte reads back as `0x3f`, not `0`: this is expected, and running it again is harmless.

The programmer cannot write the E2PROM: `write eeprom` in the terminal and `-U eeprom:w` fail on purpose.

## Recover a board that does not answer
Sometimes neither a serial upload nor the programmer reaches the target, for example when the sketch puts it into deep sleep (DPS2) right after start-up, or when it turns off SWD (the datasheet says to hold RESET low at power-on in that case). The datasheet says a wake from DPS2 is the same as a power-on, and on my board the bootloader then skipped its wait, so the reset button did not help.

1. Unplug the target's USB and its `VCC` wire. Leave `GND`, `SWD`, `SWC` and `RST` connected.
2. Put a 1 kΩ resistor in the `RST` wire (D10 → RST). The programmer drives `RST` high for about 20 ms, and the held button would short that pin to GND. (I did it once without the resistor and nothing broke, but the pin is out of its rating for those 20 ms.)
3. Hold the target's reset button.
4. While holding it, connect `VCC` again. The target now starts in reset and does not run the sketch.
5. Still holding the button, click **Burn Bootloader** (programmer **AVR ISP**). It erases the chip and writes the bootloader.
6. Release the button. The board takes serial uploads again.

## Deep sleep after programming through SWD
After the programmer has written the chip, the sleep modes ADC noise reduction, Save, DPS0 and DPS1 may return at once instead of sleeping, until the target is powered off (unplug it for a few seconds). Idle mode is not affected; I did not test DPS2. I saw this on my board; a reset was not enough.

## Other guides

- [wolles-elektronikkiste.de](https://wolles-elektronikkiste.de/en/lgt8f328p-lqfp32-boards#larduinoisp)
- [rickygai's LGT8F328P guide (PDF)](https://github.com/rickygai/arduino/blob/main/LGT8F328P.pdf)

They call the sketch LarduinoISP, and their menu names can be older than the ones above.

## Credits

- The ISP code is based on brother_yan's [brother-yan/LGTISP](https://github.com/brother-yan/LGTISP), itself based on ArduinoISP by Randall Bohn. The changes listed at the top are mine.
- The avrdude terminal commands come from [SuperUserNameMan/LGTISP](https://github.com/SuperUserNameMan/LGTISP), a fork of brother_yan's code.
- Older projects: [LGTMCU/LarduinoISP](https://github.com/LGTMCU/LarduinoISP), [nicechao/ISP4LGT8F328P](https://github.com/nicechao/ISP4LGT8F328P).
