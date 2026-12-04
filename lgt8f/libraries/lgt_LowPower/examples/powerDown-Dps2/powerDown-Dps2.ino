/*******************************************************************************
 * This example shows how to use the DPS2 sleep mode which is an LGT8F328P     *
 * specific sleep mode. In DPS2 mode the datasheet (v1.0.5) says all IOs       *
 * return to input state with output drive and pull-ups disabled, so pins      *
 * may float (seen on 32-pin MiniEVBs; one 48-pin board kept them high).       *
 * Use external pull resistors on wake-up pins. A dim LED glow comes from      *
 * leakage current (about 0.8-3 uA), not from a pull-up (see issue #324).      *
 * Using this mode no RAM or other port state                                  *
 * retention. After wake up the chip will perform a complete power-on reset.   *
 * Wake up sources are: port D pin level change( INT0, INT1, RXD, TXD, etc) or *
 * Low Power RC timer or Reset pin.                                            *
 * Available durations for this low power mode: about 128 ms, 256 ms, 512 ms,  *
 * 1 s and SLEEP_FOREVER.                                                      *
 *******************************************************************************
 * LGT8F328D does not have DPS2 sleep mode.                                    *
 *******************************************************************************/
 
#include "lgt_LowPower.h"

void setup()
{
    // No setup is required for LowPower library
}

void loop() 
{
    delay(4000);

    // Set which pins should be the wake-up pins
    IOCWK = (1<<PORTD2) | (1<<PORTD4);

    // Enter deep sleep state for < 2 s or forever
    LowPower.deepSleep2(SLEEP_1S);

    // No code execution after deepSleep2
}
