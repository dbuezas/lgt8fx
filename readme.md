# How to install

Add the package to the arduino Boards Manager Urls:

- Go to Preferences
  - paste this url in Boards Manager URL: `https://raw.githubusercontent.com/dbuezas/lgt8fx/master/package_lgt8fx_index.json`
- Go to Tools/Board/Boards manager
  - Type `lgt8fx` in the search box
  - install lgt8fx

Now the boards appear in the IDE. You can also select clock speeds, [upload speeds and generic boards with external crystal](./docs/arduino/readme.md).

<img src="./docs/arduino/boards_manager.png" alt="Boards Manager" width="550">
<img src="./docs/arduino/variants.png" alt="Variants" width="550">
<img src="./docs/arduino/clock.png" alt="Clock" width="550">
<img src="./docs/arduino/clock-source.png" alt="External Clock" width="550">

32 MHz is twice as fast as a conventional arduino nano! Actually _even faster_ as many operations take fewer clock cycles than in the atmega328p. Check out some [benchmarks](https://github.com/dbuezas/lgt8fx/discussions/77). On top of that, some math operations run up to 11 times faster with the computation accelerator, through the [lgt_math](lgt8f/libraries/lgt_math/readme.md) library (a 32/16 division takes 55 cycles instead of 615; sums of products up to 6 times faster).

# Uploading

## Through the serial port (bootloader)

Select the port and click Upload, as with any Arduino. If the upload fails with `not in sync`, check `Tools`/`Upload speed`:

- **57600**: the bootloader of this core (the one `Burn Bootloader` writes).
- **115200** or **19200**: some boards come with a different factory bootloader. Try these if 57600 does not work.

After a watchdog reset, the core turns the watchdog off before `setup()`, so a sketch that uses the watchdog can still be replaced by a normal upload.

On the 328P the core runs the watchdog from the 32 kHz RC oscillator, so its times are 4 times those of an ATmega: `wdt_enable(WDTO_15MS)` gives about 64 ms, `WDTO_1S` 4 s, `WDTO_8S` 32 s (datasheet, WDTCSR table; I measured the 64 ms on a 328P). The `SLEEP_*` periods of the lgt_LowPower library already use the real times.

## Through a programmer (no bootloader, or to burn one)

Use a second LGT board with the bundled ISP sketch as programmer (an ATmega328P Arduino works too). The guide is in [ISP/readme.md](lgt8f/libraries/ISP/readme.md): wiring, how to burn the bootloader, and how to recover a board that does not answer any more.

- **The capacitor on the programmer's reset:** avrdude toggles DTR when it opens the port, and DTR resets the programmer board. A capacitor (e.g. 10 µF, minus side to `GND`) between the programmer's `RESET` and `GND` pins (as in the guide) keeps it running. Without it, the programmer restarts first: the upload may still work, about 2 s slower, or fail (#319).
- **Some purple LQFP32 boards** may not work as programmers (seen with both CH9340C and CH340C USB chips). On some with a CH9340C, lifting pin 8 of that chip fixed it; on others it did not (#312). If your programmer gives `not in sync` or reads signature `0x000000`, try another board as programmer.
- In my experience, loose jumper wires cause many failures: keep the wires short and firm.

# PlatformIO

Each release zip is also a PlatformIO platform, with the same core, the same build flags and the same version as the Arduino package. Put the release you want in `platformio.ini` (3.0.0 is the first one with PlatformIO support):

```ini
[env:nano]
platform = https://github.com/dbuezas/lgt8fx/releases/download/v3.3.0/lgt8f-3.3.0.zip
board = LGT8F328P
framework = arduino
```

To follow `master` instead of a release: `platform = https://github.com/dbuezas/lgt8fx.git`.

Without a `framework` line, the project builds bare-metal (plain C or C++ with avr-libc, without the Arduino core). For the LGT registers (`PMX0` and `DACON` on the 328P, the E2PROM ones, ...) and the chip defines (`__LGT8F__`, `__LGT8FX8P__`, ...), add `#include <pins_arduino.h>` after `#include <avr/io.h>`: it is the board's variant header, the one `Arduino.h` includes in a sketch, so it also has the Arduino pin names (`A0`, `SCK`, `D13`, ...). `F_CPU` is the board's clock, but nothing sets the clock and nothing else of the core's start-up runs (`lgt8f/cores/lgt8f/main.cpp`): for the full 32 MHz, call `clock_prescale_set(clock_div_1)` from `<avr/power.h>` first.

The platform `lgt8f` in the PlatformIO registry (`platform = lgt8f`, by darkautism) is not this one: it installs this core's version 2.0.7 from 2023 (as `darkautism/framework-lgt8fx`), without the fixes since then.

Boards (`pio boards lgt8fx`), one per entry of the Arduino `Variant` menu:

| `board =`                 | Arduino variant                     |
| ------------------------- | ----------------------------------- |
| `LGT8F328P`               | 328P-LQFP32 (nano style, WAVGAT...) |
| `lgt8f328p-LQFP48`        | 328P-LQFP48 MiniEVB                 |
| `lgt8f328p-wemos-TTGO-XI` | 328P-LQFP32 wemos-TTGO-XI           |
| `LGT8F328P-SSOP20`        | 328P-SSOP20 (green pseudo pro mini) |
| `lgt8f328d`               | 328D                                |

The board ids are the same as in the old `darkautism/pio-lgt8fx` platform, so a project that used it only needs the new `platform =` line.

The default is the internal 32 MHz oscillator without divider, and uploads at 57600 baud (the bootloader of this core). The other choices of the Arduino menus:

```ini
; External 16 MHz crystal (clock_source: 1 = internal 32 MHz, 2 = external)
board_build.clock_source = 2
board_build.f_osc = 16000000L
board_build.f_cpu = 16000000L

; Clock divider: f_cpu = f_osc / 1, 2, 4, 8, 16 or 32 (here 32 MHz / 4)
board_build.f_cpu = 8000000L

; Emulated E2PROM size in KB: 0 (off), 1 (default), 2, 4, 8 (see "E2PROM size" below)
board_build.e2prom_kb = 0

; Factory bootloaders that need another upload speed
upload_speed = 115200

; Upload through the ISP programmer (erases the bootloader)
upload_protocol = stk500v1
upload_speed = 115200
upload_port = /dev/ttyUSB1
```

The board files (`lgt8f/boards/*.json`) are generated from `lgt8f/boards.txt` by `node platformio-boards.js`; the release script runs it too. Burning the bootloader and setting fuses are not supported from PlatformIO: use the Arduino IDE for that.

# Recommended read

Tutorials and details about this board:
[LGT8F328P - LQFP32 Boards • Wolles Elektronikkiste](https://wolles-elektronikkiste.de/en/lgt8f328p-lqfp32-boards)

# Discussions, ideas, questions and show your project

- Explore the discussions: https://github.com/dbuezas/lgt8fx/discussions

# Features

- [x] [Fast_IO update](./lgt8f/libraries/lgt328p/examples/lgt8fx8p_fastio/lgt8fx8p_fastio.ino)
- [x] [In-menu external clock support](./docs/external-clock/readme.md) (by [#seisfeld](https://github.com/seisfeld))
- [x] [In menu generic boards support with 1, 2, 4, 8, 12, 16 and 32 MHz](./lgt8f/boards.txt)
- [x] [Automatic prescaler setup](./lgt8f/cores/lgt8f/main.cpp#L251)
- [x] [Digital Analog Converter](./lgt8f/libraries/lgt328p/examples/dac0_sinus/dac0_sinus.ino)
- [x] [Voltage References](./lgt8f/libraries/lgt328p/examples/adc_i2v56/adc_i2v56.ino) INTERNAL1V024/INTERNAL2V048/INTERNAL4V096/DEFAULT/EXTERNAL (useful for example for analogRead or DAC analogWrite via analogReference(xxx));
- [x] [Analog Comparators](./lgt8f/libraries/lgt_comparator/readme.md): both comparators with every input, hysteresis, filter, interrupts, output pin, Timer 1 capture, ADC trigger and wake-up (`lgt_comparator` library with examples, LGT8F328P)
- [x] [Differential Amplifier](./docs/differential-amplifier/readme.md). See this [Example](./lgt8f/libraries/differential_amplifier/examples/all_vs_all/all_vs_all.ino).
- [x] [Computation Accelerator](./lgt8f/libraries/lgt_math/readme.md): fast division, multiply-add with a 32-bit accumulator, and sums of products (`lgt_math` library with examples, LGT8F328P)
- [x] [SoftwareSerial at any clock speed](https://github.com/dbuezas/lgt8fx/pull/26). Updated implementation without timing tables by [#jg1uaa](https://github.com/jg1uaa)
- [x] [2 to 6 high current 80ma IO pins](https://github.com/dbuezas/lgt8fx/issues/21#issuecomment-657020605) (thanks [#rokweom](https://github.com/rokweom))
- [x] [328p ISP programmer](./lgt8f/libraries/ISP/readme.md) (based on [#brother-yan](https://github.com/brother-yan/LGTISP)'s LGTISP)
- [x] [SSOP20 328p Support](https://github.com/dbuezas/lgt8fx/pull/16) (by [#LaZsolt](https://github.com/LaZsolt))
- [x] [Accurate delayMicroseconds](https://github.com/dbuezas/lgt8fx/issues/18) (by [#LaZsolt](https://github.com/LaZsolt))
- [x] [Faster Analog Read](https://github.com/dbuezas/lgt8fx/pull/32) (by [#jayzakk](https://github.com/jayzakk))
- [x] [Fixed analogReference](https://github.com/dbuezas/lgt8fx/issues/27) (reported by [#macron0](https://github.com/macron0))
- [x] [Enabled AREF pin as A10 analog input](https://github.com/dbuezas/lgt8fx/pull/36) (by [#jayzakk](https://github.com/jayzakk))
- [x] [Power reduce register definitions](https://github.com/dbuezas/lgt8fx/pull/46) (by [#KooLru](https://github.com/KooLru))
- [x] [Support for interrupts on all timers and comparators](https://github.com/dbuezas/lgt8fx/pull/40) (by [#jayzakk](https://github.com/jayzakk))
- [x] [Arduino EEPROM API](https://github.com/dbuezas/lgt8fx/pull/64) (by [#SuperUserNameMan](https://github.com/SuperUserNameMan))
- [x] E2PROM size menu (Tools > E2PROM size), see below
- [ ] Lock bits. It seems this micro controller doesn't have flash lock bits.
- [ ] V-USB (`VUsbKeyboard`, `VUsbMouse`, `VUsbDevice`, `usbdrv`): bundled, but untested on the LGT. Its assembly code counts ATmega328P cycles, and the LGT runs many instructions in fewer cycles, so the USB bit timing is most likely wrong. It only builds at 12 or 16 MHz, and V-USB needs a crystal at those clocks: pick External 12MHz or External 16MHz with divider 1 (internal 32 MHz /2 compiles, but the RC oscillator is not accurate enough).

# E2PROM size
The LGT has no real EEPROM: it emulates one in the top of the program flash, and each 1 KB of E2PROM
uses 2 KB of flash. Tools > E2PROM size picks the size; the core turns the emulation on with it at
start-up, and it is the default of the E2PROM library's `lgt_eeprom_init()`.

| E2PROM | Flash it uses | Max sketch size | Upload |
|---|---|---|---|
| Off | none | 29696 | serial (bootloader) |
| 1 KB (default) | 0x7800-0x7FFF | 29696 | serial (bootloader) |
| 2 KB | 0x7000-0x7FFF | 28672 | programmer only |
| 4 KB | 0x6000-0x7FFF | 24576 | programmer only |
| 8 KB | 0x4000-0x7FFF | 16384 | programmer only |

The serial bootloader sits at 0x7400-0x77FF, where a 2 KB or bigger E2PROM would be. So 2, 4 and
8 KB are for uploads with a programmer (Sketch > Upload Using Programmer, e.g. the ISP sketch), which
erase the bootloader. With "Off" the bootloader still takes its place, so the limit stays 29696 for
serial uploads.

The core never lets the E2PROM cover a serial bootloader: at start-up, if the chosen size would, it
uses the biggest size that fits above it (`lgt_e2prom_max_kb()`), and so does
`EEPROM.change_size()`. For example, a 2 KB sketch uploaded over serial to a board with the factory
layout gets 1 KB (`EEPROM.length()` tells), and the board keeps taking serial uploads. Without a
bootloader (uploaded with a programmer) every size works as chosen.

On the 328P and the SSOP20, the "bootloader at ..." options move the serial bootloader just below the E2PROM, so
serial uploads keep working with any size. Burn the bootloader once (Tools > Burn Bootloader, with a
programmer such as the ISP sketch) after picking one of them:

| E2PROM | Bootloader at | Max sketch size | File |
|---|---|---|---|
| Off | 0x7C00 | 31744 | `optiboot_lgt8f328p_e0.hex` (SSOP20: `optiboot_lgt8f328ps20_e0.hex`) |
| 2 KB | 0x6C00 | 27648 | `optiboot_lgt8f328p_e2.hex` (SSOP20: `optiboot_lgt8f328ps20_e2.hex`) |
| 4 KB | 0x5C00 | 23552 | `optiboot_lgt8f328p_e4.hex` (SSOP20: `optiboot_lgt8f328ps20_e4.hex`) |
| 8 KB | 0x3C00 | 15360 | `optiboot_lgt8f328p_e8.hex` (SSOP20: `optiboot_lgt8f328ps20_e8.hex`) |

Keep the same option for every upload to that board. A sketch built for another size does not
erase the bootloader (see above), but it gets a smaller E2PROM, or none (with the bootloader at
0x7C00). Factory boards come with the
1 KB layout (bootloader at 0x7400). These options are for the 328P and the SSOP20: on the 328D,
Burn Bootloader fails because there is no such file.

Calling `lgt_eeprom_init()` with more than the menu's size uses flash that the build did not reserve
(it may hold the sketch).

# Serial buffers

`Tools`/`Serial buffers` sets the size of the receive and send buffers of `Serial`. `64 (normal)` is the default. `32` and `16` leave 64 or 96 more bytes of RAM for the sketch; with `16`, read incoming data often, or bytes get lost. In PlatformIO, use `build_flags = -DSERIAL_RX_BUFFER_SIZE=32 -DSERIAL_TX_BUFFER_SIZE=32`.

# Timers
This chip has more timers, each with more features than the atmega328p.
Explore, configure and visualize timers for both atmega328p and lgt328p with this online tool [https://github.com/dbuezas/arduino-web-timers](https://github.com/dbuezas/arduino-web-timers)
<img width="800" alt="image" src="https://user-images.githubusercontent.com/777196/221049698-d2a51443-73c8-42d7-8e85-b46f25c42dc7.png">


# Differences to original core [Larduino_HSP v3.6c](https://github.com/Edragon/LGT/tree/master/1-LGT8F328/SDK/Arduino/HSP/HSP%20Patch%20File/Larduino_HSP_3.6c/Larduino_HSP_v3.6c)

- Support 32 MHz and other clock speeds
- Selectable ADC resolution (Arduino compatible default is 10 bits)
- Differential Amplifier API
- Better Boards Menu
- Installation via Board Manager Urls
- SoftwareSerial @32 MHz
- FastIO ported from https://github.com/LGTMCU/Larduino_HSP

# Power consumption @ 5v

| Clock | Pro mini style w/o power LED | Pro mini style | Nano style |
| ----- | ---------------------------- | -------------- | ---------- |
| 32MHz | 12.7mA                       | 15.0mA         | 32.6mA     |
| 16MHz | 9.2mA                        | 11.5mA         | 27.8mA     |
| 8MHz  | 7.1mA                        | 9.4mA          | 25.4mA     |
| 4MHz  | 5.9mA                        | 8.2mA          | 23.3mA     |
| 2MHz  | 5.3mA                        | 7.6mA          | 23.4mA     |
| 1MHz  | 5.0mA                        | 7.3mA          | 22.8mA     |

# Example boards:

## *-->LGT8F328P-SSOP20*

#### [Pro Mini Style SSOP20](../../wiki/Pro-Mini-Style---SSOP20)

<img src="./docs/boards/lgt8f328p_pro_mini_ssop20_pinout.png" alt="Pro Mini style SSOP20 pinout" width="800">
Pinout by [wollewald](https://github.com/wollewald)

## *-->LGT8F328P-LQFP32*

#### [WAVGAT Pro Mini Pseudo Clone](../../wiki/WAVGAT-Pro-Mini-Pseudo-Clone)

Chip marked as AVGA328P.

<img src="./docs/boards/lgt8f328p_wavgat_pro_mini_pinout.png" alt="Wavgat Pro Mini pseudo-clone pinout" width="800">

Pinout made with the generator in [docs/boards/pinouts](./docs/boards/pinouts), based on [wollewald](https://github.com/wollewald)'s pinouts

#### Pro Mini style

<img src="./docs/boards/lgt8f328p_pro_mini_qfp32l_pinout.png" alt="Pro Mini style pinout" width="800">

Pinout by [wollewald](https://github.com/wollewald) Visit his Electronic projects blog here https://wolles-elektronikkiste.de/en/

#### [Nano Style](../../wiki/Nano-Style)

<img src="./docs/boards/lgt8f328p_nano_qfp32l_pinout.png" alt="Nano style" width="800">

Pinout by [wollewald](https://github.com/wollewald)

#### [Wemos TTGO XI](../../wiki/Wemos-TTGO-XI)

<img src="./docs/boards/lgt8f328p_ttgo_xi_pinout.png" alt="Wemos TTGO XI pinout" width="800">

Pinout made with the generator in [docs/boards/pinouts](./docs/boards/pinouts), based on [wollewald](https://github.com/wollewald)'s pinouts

#### Uno style (blue, LGT8F328 UNO R3)

The most common LGT Uno sold now (USB-C or USB-B, CH340, 16 MHz crystal).

<img src="./docs/boards/lgt8f328p_uno_blue_pinout.png" alt="Uno style, blue LGT8F328 UNO R3 pinout" width="800">

Pinout made with the generator in [docs/boards/pinouts](./docs/boards/pinouts), based on [wollewald](https://github.com/wollewald)'s pinouts

#### Uno style (keyes, 3-row headers)

<img src="./docs/boards/lgt8f328p_uno_qfp32l_pinout.png" alt="Uno style pinout" width="800">

Pinout made with the generator in [docs/boards/pinouts](./docs/boards/pinouts), based on [wollewald](https://github.com/wollewald)'s pinouts

## *-->LGT8F328D-LQFP32*

#### LARDUINO Uno style

<img src="./docs/boards/lgt8f328d_larduino_uno_pinout.png" alt="Larduino Uno style pinout" width="800">

Pinout made with the generator in [docs/boards/pinouts](./docs/boards/pinouts), based on [wollewald](https://github.com/wollewald)'s pinouts

## *-->LGT8F328P-LQFP48*

#### Nano style

<img src="./docs/boards/lgt8f328p_nano_qfp48l_pinout.png" alt="Nano style" width="800">
Pinout by [wollewald](https://github.com/wollewald)

#### Uno style

<img src="./docs/boards/lgt8f328p_uno_qfp48l_pinout.png" alt="Uno style LQFP48 pinout" width="800">

Pinout made with the generator in [docs/boards/pinouts](./docs/boards/pinouts), based on [wollewald](https://github.com/wollewald)'s pinouts

Like these pinouts? [Make](./docs/boards/pinouts/README.md) more for other boards!

# Docs & links

- Check the [Wiki](https://github.com/dbuezas/lgt8fx/wiki) for more content by contributors
- And you may also find something in the closed [Issues](https://github.com/dbuezas/lgt8fx/issues?utf8=%E2%9C%93&q=is%3Aissue)
- Core is based on [Larduino_HSP v3.6c](https://github.com/Edragon/LGT/tree/master/1-LGT8F328/SDK/Arduino/HSP/HSP%20Patch%20File/Larduino_HSP_3.6c/Larduino_HSP_v3.6c) with fastIO backported from https://github.com/LGTMCU/Larduino_HSP
- And inspired from Ralph Bacon's video: https://youtu.be/Myfeqrl3QP0 (Check his channel, he's uploaded a lot of great videos)
- Great place to gather data about these boards: https://github.com/RalphBacon/LGT8F328P-Arduino-Clone-Chip-ATMega328P
- Datasheet [(Chinese) LGT8FX8P_databook_V1.04](./docs/LGT8FX8P_databook_v1.0.4.ch.pdf)
- Datasheet [(English) LGT8FX8P_databook_V1.04](./docs/LGT8FX8P_databook_v1.0.4.en.pdf) thanks to [#metallurge](https://github.com/RalphBacon/LGT8F328P-Arduino-Clone-Chip-ATMega328P/issues/2#issuecomment-517952757)
- Datasheet [(English) LGT8FX8P_databook_V1.05](https://github.com/watterott/LGT8F328P-Testing/raw/master/LGT8FX8P_databook_v1.0.5-English.pdf) By [Watterrott](https://github.com/watterott/LGT8F328P-Testing)
- [Instruction set clk vs avr](https://docs.google.com/spreadsheets/d/1EzwMkWOIMNDqnjpbzuchsLx5Zq_j927tvAPgvmSuP6M/edit?usp=sharing) By unknown, claim if you are the author
- [Work on the differential amplifier](./docs/differential-amplifier/readme.md)
- "Forbiden tech from China has arrived" https://www.avrfreaks.net/forum/forbiden-tech-china-has-arrived?page=all
- Larduino ISP for 328d https://github.com/Edragon/LGT/tree/master/Toolchain/LarduinoISP-master
- https://www.eevblog.com/forum/projects/anyone-here-interested-in-the-logic-green-avrs-lgt8f328p/
- http://coultersmithing.com/forums/viewtopic.php?f=6&t=1149
- LGT SDK Builder
  - "very useful during development, hopefully others can find it helpful too." @sengit
  - Document page : http://www.lgtic.com/2017/11/11/lgtsdk_builder/
  - Download link : http://www.lgtic.com/upload/tools/lgtsdk_builder/LGTSDK_Builder_latest.rar

PS: Just want to say thanks for this git, helped me a lot!
# Disclaimer

I have no association with Arduino, Logic Green, Atmel or anything. I just wanted to have a convenient way to use these boards and get them to work without hacks at max speed

# Releases

Releases are made by hand: run the "Manual Release" action on GitHub (Actions → Manual Release → Run workflow).

It does these steps:
* Write the new version into `lgt8f/platform.txt`, build the release zip (`dist/lgt8f-X.Y.Z.zip`, not committed) and add the new version to `package_lgt8fx_index.json` (`make.js`)
* Create the GitHub release `vX.Y.Z` and upload the zip to it
* Commit and push only `package_lgt8fx_index.json` and the version line in `lgt8f/platform.txt`

The action is in `.github/workflows/manual_release.yaml`.

# Download stats

https://tooomm.github.io/github-release-stats/?username=dbuezas&repository=lgt8fx

# Thanks

- [#Larduino_HSP](https://github.com/LGTMCU/Larduino_HSP) for doing 90% of the work
- [#RalphBacon](https://github.com/RalphBacon) introducing most of us to the board
- [#dcfusor](https://github.com/dcfusor) for help with fast io backporting
- [#HI-SEBA](https://github.com/HI-SEBA) for help with software serial
- [#dwillmore](https://github.com/dwillmore) for creating the wiki, serial adapter troubleshooting, more examples of boards and wemos-TTGO-XI board support
- [#seisfeld](https://github.com/seisfeld) for adding in-menu support for an external oscillator
- [#jg1uaa](https://github.com/jg1uaa) for the updated Software Serial without timing tables and missing methods
- [#LaZsolt](https://github.com/LaZsolt) for adding SSOP20 lgt8f328p support and accurate delayMicroseconds
- [#jayzakk](https://github.com/jayzakk) for fixing the ADC prescaler for faster analog reads
- [#wollewald](https://github.com/wollewald) for all the pinout diagrams 

[!["Buy Me A Coffee"](https://www.buymeacoffee.com/assets/img/custom_images/orange_img.png)](https://www.buymeacoffee.com/dbuezas)
## Star History

[![Star History Chart](https://api.star-history.com/svg?repos=dbuezas/lgt8fx&type=Date)](https://star-history.com/#dbuezas/lgt8fx&Date)
