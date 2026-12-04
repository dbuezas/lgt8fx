/*
  main.cpp - Main loop for Arduino sketches
  Copyright (c) 2005-2013 Arduino Team.  All right reserved.

  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.

  This library is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
  Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public
  License along with this library; if not, write to the Free Software
  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
*/

#include <stdint.h>
#include <avr/wdt.h>
#include <Arduino.h>

#if defined(__LGT8FX8E__) || defined(__LGT8FX8P__)
// After a WDT reset the WDT keeps running, so turn it off before the sketch
// starts (the serial bootloader does this too, but not every sketch has one).
// Only WDRF is cleared, so without a bootloader setup() can still read the
// other reset flags. (The serial bootloader clears MCUSR itself.)
// `used` keeps it: without it LTO dropped this function, so it never ran.
void __patch_wdt(void) \
	     __attribute__((naked)) \
	     __attribute__((used)) \
	     __attribute__((section(".init3")));
void __patch_wdt(void)
{
	MCUSR &= ~(1 << WDRF);
	wdt_disable();
}

// The serial bootloaders (this core's optiboot and the factory ones) have no
// hardware boot section. They put a jump to themselves in the reset vector and
// move the sketch's reset jump into the WDT vector (vector 6). So a WDT
// interrupt lands here, at the start of the sketch, instead of in
// ISR(WDT_vect), and the sketch restarts from setup() (issues #336, #317).
// This runs first thing after reset: if the WDT interrupt is what brought us
// here, it calls the real WDT handler, which returns to the interrupted code.
// Nothing may be clobbered: only r24 and SREG are used, saved in .noinit.
// (This used to live in libraries/WDT/WDT.h and only worked with that header.)
volatile uint8_t __lgt_wdt_r24 __attribute__((used, section(".noinit")));
volatile uint8_t __lgt_wdt_sreg __attribute__((used, section(".noinit")));

void __lgt_wdt_vector_fix(void) \
	     __attribute__((naked)) \
	     __attribute__((used)) \
	     __attribute__((section(".init0")));
void __lgt_wdt_vector_fix(void)
{
	__asm__ __volatile__ (
		"sts  __lgt_wdt_r24, r24  \n\t"
		"in   r24, __SREG__       \n\t"
		"sts  __lgt_wdt_sreg, r24 \n\t"
#if defined(__LGT8FX8P__)
		// A real WDT reset sets WDRF (and forces WDE on): never treat that as
		// an interrupt. On the interrupt path WDRF is 0, because the
		// bootloader or __patch_wdt cleared it at start-up.
		"in   r24, %[mcusr]       \n\t"
		"sbrc r24, %[wdrf]        \n\t"
		"rjmp 1f                  \n\t"
		"lds  r24, %[wdtcsr]      \n\t"
		// WDT interrupt pending (WDIF), and the WDT is in interrupt mode
		// (WDIE) or interrupt+reset mode (WDE; the hardware clears WDIE when
		// it takes the interrupt, as on AVR)?
		"sbrs r24, %[wdif]        \n\t"
		"rjmp 1f                  \n\t"
		"sbrc r24, %[wdie]        \n\t"
		"rjmp 2f                  \n\t"
		"sbrs r24, %[wde]         \n\t"
		"rjmp 1f                  \n\t"
		"2:                       \n\t"
		// Clear WDIF (write 1). WDIE and WDE stay as they are, as on AVR.
		"sts  %[wdtcsr], r24      \n\t"
#else
		"lds  r24, %[wdtcsr]      \n\t"
		// LGT8F328D: same test as the old WDT.h (WDIE), which turns WDIE off.
		"sbrs r24, %[wdie]        \n\t"
		"rjmp 1f                  \n\t"
		"andi r24, %[nwdie]       \n\t"
		"sts  %[wdtcsr], r24      \n\t"
#endif
		"lds  r24, __lgt_wdt_sreg \n\t"
		"out  __SREG__, r24       \n\t"
		"lds  r24, __lgt_wdt_r24  \n\t"
		"jmp  __vector_6          \n\t"
		"1:                       \n\t"
		"lds  r24, __lgt_wdt_sreg \n\t"
		"out  __SREG__, r24       \n\t"
		"lds  r24, __lgt_wdt_r24  \n\t"
		:
		: [wdtcsr] "i" (_SFR_MEM_ADDR(WDTCSR)), [wdif] "i" (WDIF), [wdie] "i" (WDIE), [wde] "i" (WDE), [mcusr] "I" (_SFR_IO_ADDR(MCUSR)), [wdrf] "i" (WDRF),
		  [nwdie] "i" ((uint8_t)~(1 << WDIE))
	);
}
#endif

#if defined(__LGT8FX8P__)
// Turn on the E2PROM emulation (1 KB, the E2PROM library's default) before
// any global constructor runs. ECCR resets to 0x0C (emulation off), and the
// bootloader leaves it off. eeprom_lgt8fx.c needs it on. Interrupts are still
// off here, so the two writes stay within the 6-cycle window (datasheet
// v1.0.5, ECCR).
void __lgt_eccr_init(void) \
	     __attribute__((naked)) \
	     __attribute__((used)) \
	     __attribute__((section(".init3")));
void __lgt_eccr_init(void)
{
	ECCR = 0x80;
	ECCR = 0x4C;
}
#endif

// Declared weak in Arduino.h to allow user redefinitions.
int atexit(void (* /*func*/ )()) { return 0; }

// Weak empty variant initialization function.
// May be redefined by variant files.
void initVariant() __attribute__((weak));
void initVariant() { }

void setupUSB() __attribute__((weak));
void setupUSB() { }

void sysClock(uint8_t mode)
{
	if(mode == EXT_OSC) {
		// set to right prescale
		LGT_TIMED_WRITE(CLKPR, 0x01);

		asm volatile ("nop");
		asm volatile ("nop");

		// enable external crystal
		LGT_TIMED_WRITE(PMCR, 0x97);

		// Wait for the crystal to start before switching to it: if it is
		// not running, the system stops working after the switch
		// (datasheet v1.0.5, clock source switching). The datasheet only
		// says "normally a wait in the us range is enough". This was 4096
		// cycles (256 us), short for a crystal: MHz crystals usually need
		// 1-2 ms, and LGT's own core (Larduino_HSP) waits 20 ms. The clock
		// is still the internal RC here, at 16 MHz after the CLKPR write
		// above, so 32000 cycles are 2 ms. This only costs boot time when
		// the external crystal is selected.
		_lgt8fx_delay_cycles(32000);

		// switch to external crystal
		LGT_TIMED_WRITE(PMCR, 0xb7);

		// waiting for crystal stable
		_lgt8fx_delay_cycles(4096);
		// set to right prescale
		LGT_TIMED_WRITE(CLKPR, 0x00);
	} else if(mode == INT_OSC) {
		// prescaler settings
		LGT_TIMED_WRITE(CLKPR, 0x01);

		// switch to internal crystal
		LGT_TIMED_WRITE(PMCR, PMCR & 0x9f);

		// disable external crystal
		LGT_TIMED_WRITE(PMCR, PMCR & 0xfb);
	}
}	
        // In 328D, save of reference voltage1 calibration value
uint8_t _VCAL_1_;

void lgt8fx8x_init()
{
#if defined(__LGT8F_SSOP20__)
	LGT_TIMED_WRITE(PMXCR, PMXCR | 0x07);
#endif

#if defined(__LGT8FX8E__)
// store ivref calibration value (According to the LGT8F328D databook, if VCAL is rewritten, the value of VCAL1 can be lost.)
	_VCAL_1_ = VCAL1;

// enable 1KB E2PROM 
	LGT_TIMED_WRITE(ECCR, 0x40);

// clock source settings
#if !defined(CLOCK_SOURCE)
	if((VDTCR & 0x0C) == 0x0C) {
		// switch to external crystal
		sysClock(EXT_OSC);
	} else {
		LGT_TIMED_WRITE(CLKPR, 0x01);
	}
#endif // CLOCK_SOURCE
#else
	// enable 32KRC for WDT
	LGT_TIMED_WRITE(PMCR, PMCR | 0x10);

#if !defined(CLOCK_SOURCE)
	// clock scalar to 16MHz
	LGT_TIMED_WRITE(CLKPR, 0x01);
#endif // CLOCK_SOURCE
#endif
}

// START CHANGE BY DBUEZAS & SEISFELD & JG1UAA
void lgt8fx8x_clk_src()
{
// select clock source
#if defined(CLOCK_SOURCE)
    // override bootloader setting
    #if CLOCK_SOURCE == 1
        sysClock(INT_OSC);
    #elif CLOCK_SOURCE == 2
        sysClock(EXT_OSC);
    #endif
#endif

// select clock prescaler
#if defined(F_CPU) && defined(F_OSC)
#if !defined(F_DIV)
#define F_DIV	(F_OSC / F_CPU)
#endif
    #if F_DIV <= 1
        LGT_TIMED_WRITE(CLKPR, 0x00);
    #elif F_DIV <= 2
        LGT_TIMED_WRITE(CLKPR, 0x01);
    #elif F_DIV <= 4
        LGT_TIMED_WRITE(CLKPR, 0x02);
    #elif F_DIV <= 8
        LGT_TIMED_WRITE(CLKPR, 0x03);
    #elif F_DIV <= 16
        LGT_TIMED_WRITE(CLKPR, 0x04);
    #elif F_DIV <= 32
        LGT_TIMED_WRITE(CLKPR, 0x05);
    #elif F_DIV <= 64
        LGT_TIMED_WRITE(CLKPR, 0x06);
    #elif F_DIV <= 128
        LGT_TIMED_WRITE(CLKPR, 0x07);
    #else
        LGT_TIMED_WRITE(CLKPR, 0x08);
    #endif
#endif
}
// END CHANGE BY DBUEZAS & SEISFELD & JG1UAA

// START CHANGE BY JAYZAKK
#if defined(__LGT8F__)
__asm__ (
  "#include <avr/io.h>                \n" \
  ".section .vectors,\"ax\",@progbits \n" \
  ".func  __vectors                   \n" \
  ".weak __vector_26                  \n" \
  "jmp   __vector_26                  \n" \
  ".weak __vector_27                  \n" \
  "jmp   __vector_27                  \n" \
  ".weak __vector_28                  \n" \
  "jmp   __vector_28                  \n" \
  ".weak __vector_29                  \n" \
  "jmp   __vector_29                  \n" \
  ".endfunc                           \n" \
  ".section .text                     \n" );
#endif
// END CHANGE BY JAYZAKK

int main(void)
{

#if defined(__LGT8F__)
	lgt8fx8x_init();
	#if defined(CLOCK_SOURCE)
	    lgt8fx8x_clk_src();
	#endif
#endif	

	init();

	initVariant();

#if defined(USBCON)
	USBDevice.attach();
#endif

	setup();
    
	for (;;) {
		loop();
		if (serialEventRun) serialEventRun();
	}
        
	return 0;
}
