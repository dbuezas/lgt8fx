# LarduinoISP

LarduinoISP turns an LGT8F328P board into a programmer for other LGT8F328P boards. The programmer talks to the target through its debug pins (SWD and SWC) and acts like an "AVR ISP" (STK500) to the Arduino IDE and avrdude.

Use it to:
- burn a bootloader (`Tools`/`Burn Bootloader`), for example the new bootloaders of this core or a different E2PROM size;
- upload a sketch without a bootloader (`Sketch`/`Upload Using Programmer`);
- bring back a board that no longer takes serial uploads.

Use the sketch that comes with this core: `File`/`Examples`/`LarduinoISP`/`LarduinoISP`.

## Make the programmer

You need a second LGT8F328P board.

1. Open `File`/`Examples`/`LarduinoISP`/`LarduinoISP` and upload it to that board like any other sketch. The default menu settings are fine: the sketch drives the serial port itself, with its own receive buffer (255 bytes). (Older versions needed a 250-byte `Serial buffers` setting.)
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

## Burn a bootloader

1. Select the target board and its options in `Tools`. `Variant` and `E2PROM size` pick the bootloader file: get them right.
2. `Tools`/`Programmer`/`AVR ISP`.
3. `Tools`/`Burn Bootloader`.

The target now takes sketches over serial again.

## Upload a sketch through the programmer

1. Select the target board and its options in `Tools`.
2. `Tools`/`Programmer`/`AVR ISP`.
3. `Sketch`/`Upload Using Programmer` (or hold Shift and click Upload).

This erases the bootloader: serial uploads stop working on that board until you burn the bootloader again.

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

Their menu names can be older than the ones above.

## Credits

- The ISP code is by brother_yan: [brother-yan/LGTISP](https://github.com/brother-yan/LGTISP), based on ArduinoISP by Randall Bohn.
- [SuperUserNameMan/LGTISP](https://github.com/SuperUserNameMan/LGTISP) is a fork with extra avrdude terminal commands (reading the flash and the E2PROM back).
- Older projects: [LGTMCU/LarduinoISP](https://github.com/LGTMCU/LarduinoISP), [nicechao/ISP4LGT8F328P](https://github.com/nicechao/ISP4LGT8F328P).
