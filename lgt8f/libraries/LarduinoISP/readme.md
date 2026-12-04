Improved version and more detailed documentation: https://github.com/SuperUserNameMan/LGTISP

adapted: https://github.com/dbuezas/lgt8fx/

source: https://github.com/brother-yan/LGTISP

# LGTISP

LGT8Fx8P ISP download protocol implementation

## introduction

This is an implementation of LGT8Fx8P ISP download protocol. You can make arduino board as ISP for programing LGT8Fx8P.

## usage

### Prepare a board to use as Programmer
   1. In the menu select: `Tools`/`Arduino as ISP`/`SERIAL_RX_BUFFER_SIZE to 250`
   2. Open `File`/`Examples`/`LarduinoISP`/`LarduinoISP`
   3. Upload the sketch.
   4. Go back to normal serial buffer size: `Tools`/`Arduino as ISP`/`Default`
   5. Put a capacitor (e.g 10uF) between the `RESET` pin and `VCC` pin of ISP board to avoid resets while uploading. Alternatively, short `RESET` and `VCC`, but make sure to NOT press the reset button in the board.
   6. Congratulations, you have a LGTISP Programmer now!
   
### Connect the programmer to the target board

   1. Connect `VCC`, `GND`, `SWD`, `SWC` and `RST` 
      | LGTISP || LGT |
      |:-:|:-:|:-:|
      | D13 | -> | SWC |
      | D12 | -> | SWD |
      | D10 | -> | RST |
      
### Burn bootloader into LGT8Fx8P

   1. change **Programmer** to **AVR ISP**.
   2. click **Burn Bootloader**
   3. Now the target board can receive sketches via serial


### Burn sketches directly through the programmer
   1. Open the desired sketch
   2. Configure the board from `Tools` as normal
   3. Change **Programmer** to **AVR ISP**.
   4. With everything wired, in the menu go to `Sketch`/`Upload using Programmer` (alternatively hold shift while clicking the upload button)
   5. Congratulations! the sketch is now uploaded without a bootloader! Uploading via serial should't be possible anymore on that board (unless you Burn the bootloader again)

### Recover a board that does not answer
Sometimes neither a serial upload nor the programmer reaches the target, for example when the sketch puts it into deep sleep (DPS2) right after start-up, or when it turns off SWD (the datasheet says to hold RESET low at power-on in that case). The datasheet says a wake from DPS2 is the same as a power-on, and on my board the bootloader then skipped its wait, so the reset button did not help.

   1. Unplug the target's USB and its `VCC` wire. Leave `GND`, `SWD`, `SWC` and `RST` connected.
   2. Put a 1 kΩ resistor in the `RST` wire (D10 → RST). The programmer drives `RST` high for about 20 ms, and the held button would short that pin to GND. (I did it once without the resistor and nothing broke, but the pin is out of its rating for those 20 ms.)
   3. Hold the target's reset button.
   4. While holding it, connect `VCC` again. The target now starts in reset and does not run the sketch.
   5. Still holding the button, click **Burn Bootloader** (programmer **AVR ISP**). It erases the chip and writes the bootloader.
   6. Release the button. The board takes serial uploads again.

### Deep sleep after programming through SWD
After the programmer has written the chip, the sleep modes ADC noise reduction, Save, DPS0 and DPS1 may return at once instead of sleeping, until the target is powered off (unplug it for a few seconds). Idle mode is not affected; I did not test DPS2. I saw this on my board; a reset was not enough.

## Guide

[wolles](https://wolles-elektronikkiste.de/en/lgt8f328p-lqfp32-boards#larduinoisp)

[rickygai](https://github.com/rickygai/arduino/blob/main/LGT8F328P.pdf)

## author

ISP code: brother_yan
This page: dbuezas

## reference

[LarduinoISP](https://github.com/LGTMCU/LarduinoISP)  
[ISP4LGT8F328P](https://github.com/nicechao/ISP4LGT8F328P)
