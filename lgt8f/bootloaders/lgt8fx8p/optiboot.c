/**********************************************************/
/* Optiboot bootloader for Arduino                        */
/*                                                        */
/* http://optiboot.googlecode.com                         */
/*                                                        */
/* Arduino-maintained version : See README.TXT            */
/* http://code.google.com/p/arduino/                      */
/*  It is the intent that changes not relevant to the     */
/*  Arduino production envionment get moved from the      */
/*  optiboot project to the arduino project in "lumps."   */
/*                                                        */
/* Heavily optimised bootloader that is faster and        */
/* smaller than the Arduino standard bootloader           */
/*                                                        */
/* Enhancements:                                          */
/*   Fits in 512 bytes, saving 1.5K of code space         */
/*   Background page erasing speeds up programming        */
/*   Higher baud rate speeds up programming               */
/*   Written almost entirely in C                         */
/*   Customisable timeout with accurate timeconstant      */
/*   Optional virtual UART. No hardware UART required.    */
/*   Optional virtual boot partition for devices without. */
/*                                                        */
/* What you lose:                                         */
/*   Implements a skeleton STK500 protocol which is       */
/*     missing several features including EEPROM          */
/*     programming and non-page-aligned writes            */
/*   High baud rate breaks compatibility with standard    */
/*     Arduino flash settings                             */
/*                                                        */
/* Fully supported:                                       */
/*   ATmega168 based devices  (Diecimila etc)             */
/*   ATmega328P based devices (Duemilanove etc)           */
/*                                                        */
/* Beta test (believed working.)                          */
/*   ATmega8 based devices (Arduino legacy)               */
/*   ATmega328 non-picopower devices                      */
/*   ATmega644P based devices (Sanguino)                  */
/*   ATmega1284P based devices                            */
/*   ATmega1280 based devices (Arduino Mega)              */
/*                                                        */
/* Alpha test                                             */
/*   ATmega32                                             */
/*                                                        */
/* Work in progress:                                      */
/*   ATtiny84 based devices (Luminet)                     */
/*                                                        */
/* Does not support:                                      */
/*   USB based devices (eg. Teensy, Leonardo)             */
/*                                                        */
/* Assumptions:                                           */
/*   The code makes several assumptions that reduce the   */
/*   code size. They are all true after a hardware reset, */
/*   but may not be true if the bootloader is called by   */
/*   other means or on other hardware.                    */
/*     No interrupts can occur                            */
/*     UART and Timer 1 are set to their reset state      */
/*     SP points to RAMEND                                */
/*                                                        */
/* Code builds on code, libraries and optimisations from: */
/*   stk500boot.c          by Jason P. Kyle               */
/*   Arduino bootloader    http://arduino.cc              */
/*   Spiff's 1K bootloader http://spiffie.org/know/arduino_1k_bootloader/bootloader.shtml */
/*   avr-libc project      http://nongnu.org/avr-libc     */
/*   Adaboot               http://www.ladyada.net/library/arduino/bootloader.html */
/*   AVR305                Atmel Application Note         */
/*                                                        */
/* This program is free software; you can redistribute it */
/* and/or modify it under the terms of the GNU General    */
/* Public License as published by the Free Software       */
/* Foundation; either version 2 of the License, or        */
/* (at your option) any later version.                    */
/*                                                        */
/* This program is distributed in the hope that it will   */
/* be useful, but WITHOUT ANY WARRANTY; without even the  */
/* implied warranty of MERCHANTABILITY or FITNESS FOR A   */
/* PARTICULAR PURPOSE.  See the GNU General Public        */
/* License for more details.                              */
/*                                                        */
/* You should have received a copy of the GNU General     */
/* Public License along with this program; if not, write  */
/* to the Free Software Foundation, Inc.,                 */
/* 59 Temple Place, Suite 330, Boston, MA  02111-1307 USA */
/*                                                        */
/* Licence can be viewed at                               */
/* http://www.fsf.org/licenses/gpl.txt                    */
/*                                                        */
/**********************************************************/


/**********************************************************/
/*                                                        */
/* Optional defines:                                      */
/*                                                        */
/**********************************************************/
/*                                                        */
/* BIG_BOOT:                                              */
/* Build a 1k bootloader, not 512 bytes. This turns on    */
/* extra functionality.                                   */
/*                                                        */
/* BAUD_RATE:                                             */
/* Set bootloader baud rate.                              */
/*                                                        */
/* LUDICROUS_SPEED:                                       */
/* 230400 baud :-)                                        */
/*                                                        */
/* SOFT_UART:                                             */
/* Use AVR305 soft-UART instead of hardware UART.         */
/*                                                        */
/* LED_START_FLASHES:                                     */
/* Number of LED flashes on bootup.                       */
/*                                                        */
/* LED_DATA_FLASH:                                        */
/* Flash LED when transferring data. For boards without   */
/* TX or RX LEDs, or for people who like blinky lights.   */
/*                                                        */
/* SUPPORT_EEPROM:                                        */
/* Support reading and writing from EEPROM. This is not   */
/* used by Arduino, so off by default.                    */
/*                                                        */
/* TIMEOUT_MS:                                            */
/* Bootloader timeout period, in milliseconds.            */
/* 500,1000,2000,4000,8000 supported.                     */
/*                                                        */
/* UART:                                                  */
/* UART number (0..n) for devices with more than          */
/* one hardware uart (644P, 1284P, etc)                   */
/*                                                        */
/**********************************************************/

/**********************************************************/
/* Version Numbers!                                       */
/*                                                        */
/* Arduino Optiboot now includes this Version number in   */
/* the source and object code.                            */
/*                                                        */
/* Version 3 was released as zip from the optiboot        */
/*  repository and was distributed with Arduino 0022.     */
/* Version 4 starts with the arduino repository commit    */
/*  that brought the arduino repository up-to-date with   */
/*  the optiboot source tree changes since v3.            */
/* Version 5 was created at the time of the new Makefile  */
/*  structure (Mar, 2013), even though no binaries changed*/
/* It would be good if versions implemented outside the   */
/*  official repository used an out-of-seqeunce version   */
/*  number (like 104.6 if based on based on 4.5) to       */
/*  prevent collisions.                                   */
/*                                                        */
/**********************************************************/

/**********************************************************/
/* Edit History:					  */
/*							  */
/* Mar 2013                                               */
/* 5.0 WestfW: Major Makefile restructuring.              */
/*             See Makefile and pin_defs.h                */
/*             (no binary changes)                        */
/*                                                        */
/* 4.6 WestfW/Pito: Add ATmega32 support                  */
/* 4.6 WestfW/radoni: Don't set LED_PIN as an output if   */
/*                    not used. (LED_START_FLASHES = 0)   */
/* Jan 2013						  */
/* 4.6 WestfW/dkinzer: use autoincrement lpm for read     */
/* 4.6 WestfW/dkinzer: pass reset cause to app in R2      */
/* Mar 2012                                               */
/* 4.5 WestfW: add infrastructure for non-zero UARTS.     */
/* 4.5 WestfW: fix SIGNATURE_2 for m644 (bad in avr-libc) */
/* Jan 2012:                                              */
/* 4.5 WestfW: fix NRWW value for m1284.                  */
/* 4.4 WestfW: use attribute OS_main instead of naked for */
/*             main().  This allows optimizations that we */
/*             count on, which are prohibited in naked    */
/*             functions due to PR42240.  (keeps us less  */
/*             than 512 bytes when compiler is gcc4.5     */
/*             (code from 4.3.2 remains the same.)        */
/* 4.4 WestfW and Maniacbug:  Add m1284 support.  This    */
/*             does not change the 328 binary, so the     */
/*             version number didn't change either. (?)   */
/* June 2011:                                             */
/* 4.4 WestfW: remove automatic soft_uart detect (didn't  */
/*             know what it was doing or why.)  Added a   */
/*             check of the calculated BRG value instead. */
/*             Version stays 4.4; existing binaries are   */
/*             not changed.                               */
/* 4.4 WestfW: add initialization of address to keep      */
/*             the compiler happy.  Change SC'ed targets. */
/*             Return the SW version via READ PARAM       */
/* 4.3 WestfW: catch framing errors in getch(), so that   */
/*             AVRISP works without HW kludges.           */
/*  http://code.google.com/p/arduino/issues/detail?id=368n*/
/* 4.2 WestfW: reduce code size, fix timeouts, change     */
/*             verifySpace to use WDT instead of appstart */
/* 4.1 WestfW: put version number in binary.		  */
/**********************************************************/

#define OPTIBOOT_MAJVER 5
#define OPTIBOOT_MINVER 0

#define MAKESTR(a) #a
#define MAKEVER(a, b) MAKESTR(a*256+b)

/*
 * Byte address where the bootloader starts, and the ECCR value that sets the
 * emulated E2PROM. The default is the factory layout: bootloader at 0x7400,
 * 1 KB E2PROM above it (0x7800-0x7FFF). The Makefile's lgt8f328p_e* targets
 * put the bootloader just below a 0, 2, 4 or 8 KB E2PROM instead (it uses the
 * top 2 KB of flash per KB). It must be a multiple of 1 KB (the erase page).
 */
#ifndef BOOT_START
#define BOOT_START 0x7400
#endif
#ifndef E2PROM_ECCR
#define E2PROM_ECCR 0x4C	// EEN, CP1/CP0 (reset value), ECS = 1 KB
#endif
#define XMAKESTR(a) MAKESTR(a)
#if (BOOT_START) % 1024
#error "BOOT_START must be a multiple of 1024"
#endif

#if defined (__AVR_ATmega328__) || defined(__AVR_ATmega328P__)
// boot_code : jmp BOOT_START
asm("	.section .bootv\n"
    "boot_code: .word 0x940c\n"
    ".word (" XMAKESTR(BOOT_START) ") / 2\n");
#else
#if #defined(__AVR_ATmega168__)
// boot_code : jmp to 0x3c00 (start of bootloader)
asm("	.section .bootv\n"
    "boot_code: .word 0x940c\n"
    ".word 0x1e00\n");
#endif
#endif

asm("  .section .version\n"
    "optiboot_version:  .word " MAKEVER(OPTIBOOT_MAJVER, OPTIBOOT_MINVER) "\n"
    "  .section .text\n");

#include <inttypes.h>
#include <avr/io.h>

// We don't use <avr/wdt.h> as those routines have interrupt overhead we don't need.

#include "pin_defs.h"
#include "stk500.h"
#include "lgtx8p.h"

typedef union {
	uint32_t dword;
	uint8_t byte[4];
} *pdword_t, dword_t;

#ifndef LED_START_FLASHES
#define LED_START_FLASHES 0
#endif

#ifdef LUDICROUS_SPEED
#define BAUD_RATE 230400L
#endif

/* set the UART baud rate defaults */
#ifndef BAUD_RATE
#if F_CPU >= 8000000L
#define BAUD_RATE   115200L // Highest rate Avrdude win32 will support
#elif F_CPU >= 1000000L
#define BAUD_RATE   9600L   // 19200 also supported, but with significant error
#elif F_CPU >= 128000L
#define BAUD_RATE   4800L   // Good for 128kHz internal RC
#else
#define BAUD_RATE 1200L     // Good even at 32768Hz
#endif
#endif

#ifndef UART
#define UART 0
#endif

#define BAUD_SETTING (( (F_CPU + BAUD_RATE * 4L) / ((BAUD_RATE * 8L))) - 1 )
#define BAUD_ACTUAL (F_CPU/(8 * ((BAUD_SETTING)+1)))
#define BAUD_ERROR (( 100*(BAUD_RATE - BAUD_ACTUAL) ) / BAUD_RATE)

#if BAUD_ERROR >= 5
#error BAUD_RATE error greater than 5%
#elif BAUD_ERROR <= -5
#error BAUD_RATE error greater than -5%
#elif BAUD_ERROR >= 2
#warning BAUD_RATE error greater than 2%
#elif BAUD_ERROR <= -2
#warning BAUD_RATE error greater than -2%
#endif

#if 0
/* Switch in soft UART for hard baud rates */
/*
 * I don't understand what this was supposed to accomplish, where the
 * constant "280" came from, or why automatically (and perhaps unexpectedly)
 * switching to a soft uart is a good thing, so I'm undoing this in favor
 * of a range check using the same calc used to config the BRG...
 */
#if (F_CPU/BAUD_RATE) > 280 // > 57600 for 16MHz
#ifndef SOFT_UART
#define SOFT_UART
#endif
#endif
#else // 0
#if (F_CPU + BAUD_RATE * 4L) / (BAUD_RATE * 8L) - 1 > 250
#error Unachievable baud rate (too slow) BAUD_RATE 
#endif // baud rate slow check
#if (F_CPU + BAUD_RATE * 4L) / (BAUD_RATE * 8L) - 1 < 3
#error Unachievable baud rate (too fast) BAUD_RATE 
#endif // baud rate fastn check
#endif

/* Watchdog settings */
// main() runs the WDT from the 32 kHz RC (PMCR WCLKS), where the periods are
// 2K..1024K cycles: 64 ms to 32 s (datasheet, WDTCSR). The old names here were
// the 2 MHz ones, so "32MS" was really 2 s.
#define WATCHDOG_OFF    (0)
#define WATCHDOG_64MS   (_BV(WDE))
#define WATCHDOG_128MS  (_BV(WDP0) | _BV(WDE))
#define WATCHDOG_256MS  (_BV(WDP1) | _BV(WDE))
#define WATCHDOG_512MS  (_BV(WDP1) | _BV(WDP0) | _BV(WDE))
#define WATCHDOG_1S     (_BV(WDP2) | _BV(WDE))
#define WATCHDOG_2S     (_BV(WDP2) | _BV(WDP0) | _BV(WDE))

/* Function Prototypes */
/* The main function is in init9, which removes the interrupt vector table */
/* we don't need. It is also 'naked', which means the compiler does not    */
/* generate any entry or exit code itself. */
int main(void) __attribute__ ((OS_main)) __attribute__ ((section (".init9")));
//int main(void) __attribute__ ((naked)) __attribute__ ((section (".init9")));
void putch(char);
uint8_t getch(void);
static inline void getNch(uint8_t); /* "static inline" is a compiler hint to reduce code size */
void verifySpace();
static inline void flash_led(uint8_t);
static void autobaud(void);
static void pollRx(void);
uint8_t getLen();
static inline void watchdogReset();
void watchdogConfig(uint8_t x);
#ifdef SOFT_UART
void uartDelay() __attribute__ ((naked));
#endif
void appStart(uint8_t rstFlags) __attribute__ ((naked));

/*
 * NRWW memory
 * Addresses below NRWW (Non-Read-While-Write) can be programmed while
 * continuing to run code from flash, slightly speeding up programming
 * time.  Beware that Atmel data sheets specify this as a WORD address,
 * while optiboot will be comparing against a 16-bit byte address.  This
 * means that on a part with 128kB of memory, the upper part of the lower
 * 64k will get NRWW processing as well, even though it doesn't need it.
 * That's OK.  In fact, you can disable the overlapping processing for
 * a part entirely by setting NRWWSTART to zero.  This reduces code
 * space a bit, at the expense of being slightly slower, overall.
 *
 * RAMSTART should be self-explanatory.  It's bigger on parts with a
 * lot of peripheral registers.
 */
#if defined(__AVR_ATmega168__)
#define RAMSTART (0x100)
#define NRWWSTART (0x3800)
#elif defined(__AVR_ATmega328P__) || defined(__AVR_ATmega32__)
#define RAMSTART (0x100)
#define NRWWSTART (0x7000)
#elif defined (__AVR_ATmega644P__)
#define RAMSTART (0x100)
#define NRWWSTART (0xE000)
// correct for a bug in avr-libc
#undef SIGNATURE_2
#define SIGNATURE_2 0x0A
#elif defined (__AVR_ATmega1284P__)
#define RAMSTART (0x100)
#define NRWWSTART (0xE000)
#elif defined(__AVR_ATtiny84__)
#define RAMSTART (0x100)
#define NRWWSTART (0x0000)
#elif defined(__AVR_ATmega1280__)
#define RAMSTART (0x200)
#define NRWWSTART (0xE000)
#elif defined(__AVR_ATmega8__) || defined(__AVR_ATmega88__)
#define RAMSTART (0x100)
#define NRWWSTART (0x1800)
#endif

/* C zero initialises all global variables. However, that requires */
/* These definitions are NOT zero initialised, but that doesn't matter */
/* This allows us to drop the zero init code, saving us memory */
#define buff    ((uint8_t*)(RAMSTART))

/*
 * Byte address where the bootloader starts. Flash writes at or above it are
 * refused: they would erase the bootloader itself (the erase unit is the
 * whole page that holds it), or a 1 KB emulated E2PROM above it.
 */
// (BOOT_START is set at the top of this file)

/* RX pin, read by autobaud() */
#define RX_PIN PIND
#define RX_BIT 0
/*
 * Timer 1 ticks (F_CPU/8) from the falling edge of the start bit to the
 * moment autobaud() clears the timer: pollRx() sees the edge some cycles
 * late, and that would make every measured byte a bit short. Measured on
 * a 328P at 32 MHz: about 1 tick.
 */
#ifndef AUTOBAUD_LATENCY
#define AUTOBAUD_LATENCY 1
#endif
#ifdef NO_READ
/*
 * NO_READ build (issue #345): avrdude cannot read back flash it did not write
 * in the same session.
 * - Until the first flash page is written, every flash read gives 0xFF.
 * - The first flash page write of a session erases the whole flash except
 *   the bootloader page: the sketch area and the 2 pages of the 1 KB
 *   emulated E2PROM above the bootloader (the E2PROM partition is turned
 *   off meanwhile). So nothing written before can be read back, nor read by
 *   a new sketch.
 * - E2PROM reads give 0xFF, and E2PROM writes are ignored (to make room).
 * Verify right after an upload still works. SWD can still read everything.
 */
#define ERASE_PAGE (1024)
#define ERASE_END (0x8000)
#endif
#ifdef VIRTUAL_BOOT_PARTITION
// For verify: the sketch's own bytes of the reset vector (0-3), the WDT
// vector (0x18-0x1B) and vector 26 (0x68-0x6B); one of the last two now
// holds the reset jump (see APP_VECT_NEW). Interleaved: byte i of each is
// at 3*i, 3*i+1 and 3*i+2. 12 bytes, up to the rx queue at +16.
#define savedVect ((volatile uint8_t*)(RAMSTART + SPM_PAGESIZE + 4))
/*
 * The reset vector jumps to the bootloader, so the sketch's reset jump is
 * moved to another vector, and appStart() jumps there. Vector 26 (byte
 * 0x68) is reserved on the LGT8F328P (datasheet: 保留), and every sketch
 * built with this core has a jmp there (main.cpp adds vectors 26-29). So
 * when the sketch has a jmp at 0x68, its reset jump goes there, and the WDT
 * vector (6, byte 0x18) keeps the sketch's own ISR(WDT_vect) (#336, #317).
 * Other sketches (no jmp at 0x68, e.g. a 26-vector table) keep the old
 * place, the WDT vector. The choice is read back from the flash: after the
 * patch, 0x68 holds a jmp exactly when it did before.
 */
#define APP_VECT_NEW 0x68
#define APP_VECT_OLD 0x18

#endif

/*
 * Bytes received while the LED flashes are kept here, so the 2-byte UART
 * buffer cannot overflow before the first command is read (avrdude sends
 * again when no answer comes). GPIOR1 is the write index, GPIOR2 the read index.
 */
#define rxq ((volatile uint8_t*)(RAMSTART + SPM_PAGESIZE + 16))
#define RXQ_MASK 63

/*
 * Handle devices with up to 4 uarts (eg m1280.)  Rather inelegantly.
 * Note that mega8/m32 still needs special handling, because ubrr is handled
 * differently.
 */
#if UART == 0
# define UART_SRA UCSR0A
# define UART_SRB UCSR0B
# define UART_SRC UCSR0C
# define UART_SRL UBRR0L
# define UART_UDR UDR0
#elif UART == 1
#if !defined(UDR1)
#error UART == 1, but no UART1 on device
#endif
# define UART_SRA UCSR1A
# define UART_SRB UCSR1B
# define UART_SRC UCSR1C
# define UART_SRL UBRR1L
# define UART_UDR UDR1
#elif UART == 2
#if !defined(UDR2)
#error UART == 2, but no UART2 on device
#endif
# define UART_SRA UCSR2A
# define UART_SRB UCSR2B
# define UART_SRC UCSR2C
# define UART_SRL UBRR2L
# define UART_UDR UDR2
#elif UART == 3
#if !defined(UDR1)
#error UART == 3, but no UART3 on device
#endif
# define UART_SRA UCSR3A
# define UART_SRB UCSR3B
# define UART_SRC UCSR3C
# define UART_SRL UBRR3L
# define UART_UDR UDR3
#endif

/* main program starts here */
int main(void) {
  uint8_t ch;
  uint32_t pmask;

  /*
   * Making these local and in registers prevents the need for initializing
   * them, and also saves space because code no longer stores to memory.
   * (initializing address keeps the compiler happy, but isn't really
   *  necessary, and uses 4 bytes of flash.)
   */
  register uint16_t address = 0;
  register uint16_t length;

  // After the zero init loop, this is the first code to run.
  //
  // This code makes the following assumptions:
  //  No interrupts will execute
  //  SP points to RAMEND
  //  r1 contains zero
  //
  // If not, uncomment the following instructions:
  // cli();
  asm volatile ("clr __zero_reg__");
  SP=RAMEND;  // This is done by hardware reset

  // in case we got raw chip
#if 0
  pmask = (GUID3 << 24) | (GUID2 << 16) | (GUID1 << 8) | GUID0;
  if(pmask == 0)
	OSCCAL = 0xae;
#endif

  // Adaboot no-wait mod
  ch = MCUSR;
  MCUSR = 0;
  if (ch & (_BV(WDRF) | _BV(BORF) | _BV(PORF)))
	appStart(ch);

  // WDT clock by 32KHz IRC
  PMCR = 0x80;
  PMCR = 0x93;

  // system clock: 32 MHz (the internal RC, no prescaler)
  CLKPR = 0x80;
  CLKPR = 0x00;

  // E2PROM as the bootloader was built for (1 KB by default)
  ECCR = 0x80;
  ECCR = E2PROM_ECCR;

  // autobaud() sets bit 0 when it has measured the first byte
  GPIOR0 = 0;
  GPIOR1 = 0;
  GPIOR2 = 0;

  // Timer 1 runs at F_CPU/8: it times the LED flashes and measures the baud rate.
  TCCR1B = _BV(CS11);

  // The UART is set up by autobaud(), from the first byte avrdude sends.

  // Wait 1 s for avrdude after a reset, as upstream optiboot does (it was 2 s)
  watchdogConfig(WATCHDOG_1S);

#if (LED_START_FLASHES > 0) || defined(LED_DATA_FLASH)
  /* Set LED pin as output */
  LED_DDR |= _BV(LED);
#endif

#ifdef SOFT_UART
  /* Set TX pin as output */
  UART_DDR |= _BV(UART_TX_BIT);
#endif

#if LED_START_FLASHES > 0
  /* Flash onboard LED to signal entering of bootloader */
  flash_led(LED_START_FLASHES * 8);
#endif

  // No byte during the flashes: wait for one. No watchdog reset here, so
  // without a byte the watchdog starts the sketch, as before.
  while (!(GPIOR0 & 1))
    pollRx();

  // page erased flag
  pmask = 0;

  // autobaud() ate the first byte (STK_GET_SYNC, or 0x1c from urclock).
  // Both only need the reply to their CRC_EOP.
  verifySpace();
  putch(STK_OK);

  /* Forever loop */
  for (;;) {
    /* get character from UART */
    ch = getch();

    if(ch == STK_GET_PARAMETER) {
      unsigned char which = getch();
      verifySpace();
      if (which == 0x82) {
	/*
	 * Send optiboot version as "minor SW version"
	 */
	putch(OPTIBOOT_MINVER);
      } else if (which == 0x81) {
	  putch(OPTIBOOT_MAJVER);
      } else {
	/*
	 * GET PARAMETER returns a generic 0x03 reply for
         * other parameters - enough to keep Avrdude happy
	 */
	putch(0x03);
      }
    }
    else if(ch == STK_SET_DEVICE) {
      // SET DEVICE is ignored
      getNch(20);
    }
    else if(ch == STK_SET_DEVICE_EXT) {
      // SET DEVICE EXT is ignored
      getNch(5);
    }
    else if(ch == STK_LOAD_ADDRESS) {
      // LOAD ADDRESS
      uint16_t newAddress;
      newAddress = getch();
      newAddress = (newAddress & 0xff) | (getch() << 8);
#ifdef RAMPZ
      // Transfer top bit to RAMPZ
      RAMPZ = (newAddress & 0x8000) ? 1 : 0;
#endif
      newAddress += newAddress; // Convert from word address to byte address
      address = newAddress;
      verifySpace();
    }
    else if(ch == STK_UNIVERSAL) {
      // UNIVERSAL command is ignored
      getNch(4);
      putch(0x00);
    }
    /* Write memory, length is big endian and is in bytes */
    else if(ch == STK_PROG_PAGE) {
      // PROGRAM PAGE - we support flash programming only, not EEPROM
      uint8_t *bufPtr;
      uint8_t bval;
      uint16_t len;
      length = (uint16_t)getch() << 8; /* getlen() */
      length += getch();
      bval = getch();

      // If we are in RWW section, immediately start page erase
      //if (address < NRWWSTART) __boot_page_erase_short((uint16_t)(void*)address);

      // While that is going on, read in page contents
      bufPtr = buff;
      len = length;
      do *bufPtr++ = getch();
      while (--len);

      if (bval == 'F' && address >= BOOT_START) {
	// Do not erase or write: reply STK_FAILED, so avrdude stops with an
	// error at once instead of reporting a good upload.
	verifySpace();
	putch(STK_FAILED);
	continue;
      }

      EEARL = 0; 
      EEARH = address >> 8;
      ch = EEARH >> 2;	// 1KB page size

#ifdef NO_READ
      if (pmask == 0 && bval == 'F') {
	// First flash write of this session: erase everything but the bootloader.
	// The E2PROM partition is turned off meanwhile, so that its 2 pages above
	// the bootloader are erased as plain flash.
	uint16_t a = 0;
	ECCR = 0x80;
	ECCR = 0x0C;
	do {
	  if (a != BOOT_START) {
	    EEARH = a >> 8;
	    EECR = 0x94;
	    EECR = 0x92;
	    __asm__ __volatile__ ("nop" ::);
	    __asm__ __volatile__ ("nop" ::);
	  }
	  watchdogReset();
	  a += ERASE_PAGE;
	} while (a != ERASE_END);
	// The erase took the jump to the bootloader at address 0 with it. Put it
	// back now, in case this session never writes page 0: without it, the
	// bootloader could not start after the next reset.
	// (jmp BOOT_START)
	EEARH = 0;
	EEARL = 0; EEDR = 0x0c;
	EEARL = 1; EEDR = 0x94;
	EEARL = 2; EEDR = 0x00;
	EEARL = 3; EEDR = (BOOT_START) >> 9;
	EEARL = 0;
	EECR = 0xA4;
	EECR = 0xA2;
	ECCR = 0x80;
	ECCR = E2PROM_ECCR;
	EEARH = address >> 8;
	pmask = 1;  // erased in this session
      }
#else

      if((0 == (pmask & (((uint32_t)1 << ch)))) && bval == 'F') { 
	pmask |= ((uint32_t)1 << ch);
      	// do page erase here
      	EECR = 0x94;
      	EECR = 0x92;
      	__asm__ __volatile__ ("nop" ::); 
	__asm__ __volatile__ ("nop" ::);      
      }
#endif

      // Read command terminator, start reply
      verifySpace();

      // If only a partial page is to be programmed, the erase might not be complete.
      // So check that here
      //boot_spm_busy_wait();
#ifdef NO_READ
      // E2PROM writing is left out of this build to make room.
      if (bval == 'F') {
#else
      if (bval == 'E') {
	  for(len = 0; len < length; len++) {
	    //if(address >= 1022)
	 	//break;
	    // high byte before the increment, or byte xFF lands 256 bytes up
	    EEARL = address;
	    EEARH = address >> 8;
	    address++;
	    EEDR = buff[len];
	    EECR = 0x04;
	    EECR = 0x02;
	  }
      } else {
#endif
#ifdef VIRTUAL_BOOT_PARTITION
	if ((uint16_t)(void*)address == 0) {
	  // This is the reset vector page. We need to live-patch the code so the
	  // bootloader runs.
	  //
	  // Move the RESET vector to vector 26, or to the WDT vector (see APP_VECT_NEW)
	  uint8_t *zp = buff, *xp = (uint8_t *)savedVect;
	  // (in asm: ldd reaches only 63 bytes, and the C version was ~20 bytes bigger)
	  __asm__ __volatile__ (
	    "lds  r25, %[n1]        \n\t" // 0x94 if vector 26 holds a jmp
	    "1: ld r24, Z           \n\t" // reset vector byte
	    "ldd  r18, Z + %[old]   \n\t"
	    "st   X+, r24           \n\t"
	    "st   X+, r18           \n\t"
	    "cpi  r25, 0x94         \n\t"
	    "breq 2f                \n\t"
	    "std  Z + %[old], r24   \n\t" // no jmp at vector 26: use the WDT vector
	    "2: adiw r30, %[new] / 2 \n\t"
	    "ldd  r18, Z + %[new] / 2 \n\t"
	    "st   X+, r18           \n\t"
	    "cpi  r25, 0x94         \n\t"
	    "brne 3f                \n\t"
	    "std  Z + %[new] / 2, r24 \n\t" // jmp at vector 26: use it
	    "3: sbiw r30, %[new] / 2 - 1 \n\t"
	    "cpi  r30, lo8(%[b4])   \n\t"
	    "brne 1b                \n\t"
	    // Add the jump to the bootloader at the RESET vector:
	    // jmp BOOT_START = 0c 94 00 hi8(BOOT_START / 2) (Z is buff + 4 here)
	    "ldi  r24, %[bh]        \n\t"
	    "st   -Z, r24           \n\t"
	    "st   -Z, __zero_reg__  \n\t"
	    "ldi  r24, 0x94         \n\t"
	    "st   -Z, r24           \n\t"
	    "ldi  r24, 0x0c         \n\t"
	    "st   -Z, r24           \n\t"
	    : "+z" (zp), "+x" (xp)
	    : [n1] "i" (buff + APP_VECT_NEW + 1), [b4] "i" (buff + 4), [old] "I" (APP_VECT_OLD), [new] "i" (APP_VECT_NEW), [bh] "M" ((BOOT_START) >> 9)
	    : "r18", "r24", "r25", "memory"
	  );
	}
#endif
      	// Write from programming buffer
	pdword_t wPtr = (pdword_t)buff;
      	for(length = 0; length < SPM_PAGESIZE; length+=4, wPtr++) {
	      EEARL = 0; EEDR = wPtr->byte[0];
	      EEARL = 1; EEDR = wPtr->byte[1];
	      EEARL = 2; EEDR = wPtr->byte[2];
	      EEARL = 3; EEDR = wPtr->byte[3];
	      EEARL = (address + length) & 0xff;
	      EECR = 0xA4;
	      EECR = 0xA2;
	}
      }
    }
    /* Read memory block mode, length is big endian.  */
    else if(ch == STK_READ_PAGE) {
      // READ PAGE - we only read flash
      uint8_t bval;

      length = getch() << 8;			/* getlen() */
      length += getch();
      bval = getch();

      verifySpace();
#ifndef NO_READ

      if( bval == 'E') {
	do {
	    EEARL = address;
	    EEARH = address >> 8;
	    address++;
	    EECR = 0x01;
	    __asm__ __volatile__ ("nop" ::);
	    __asm__ __volatile__ ("nop" ::);
	    putch(EEDR);
	} while (--length);
      } else
#endif
      {
      	do {
#ifdef VIRTUAL_BOOT_PARTITION
#ifdef NO_READ
	   if (pmask == 0 || bval == 'E')
	     ch = 0xff;
	   else
#endif
	   // Undo the vector patch in the bottom page, so verify passes.
	   // Flash byte, or the saved one for the 4-byte blocks at 0, 0x18 and
	   // 0x68 (in asm: the C version was ~20 bytes bigger). No RAMPZ here.
	   __asm__ (
	     "lpm  %[ch], Z           \n\t"
	     "tst  r31                \n\t" // above 0xFF: flash
	     "brne 1f                 \n\t"
	     "mov  r26, r30           \n\t"
	     "andi r26, 3             \n\t" // index in the block
	     "mov  r27, r26           \n\t"
	     "lsl  r26                \n\t"
	     "add  r26, r27           \n\t" // 3 * index (interleaved)
	     "mov  r27, r30           \n\t"
	     "andi r27, 0xfc          \n\t" // block
	     "breq 2f                 \n\t" // 0x00: savedVect[3i]
	     "subi r26, -1            \n\t"
	     "cpi  r27, %[old]        \n\t"
	     "breq 2f                 \n\t" // 0x18: savedVect[3i+1]
	     "subi r26, -1            \n\t"
	     "cpi  r27, %[new]        \n\t"
	     "brne 1f                 \n\t" // 0x68: savedVect[3i+2]
	     "2: subi r26, lo8(-(%[sv])) \n\t" // no carry: savedVect + 11 < 0x100 in its page
	     "ldi  r27, hi8(%[sv])    \n\t"
	     "ld   %[ch], X           \n\t"
	     "1:                      \n\t"
	     : [ch] "=&r" (ch)
	     : "z" (address), [sv] "i" (savedVect), [old] "M" (APP_VECT_OLD), [new] "M" (APP_VECT_NEW)
	     : "r26", "r27"
	   );
#endif
	   address++;
           putch(ch);
         } while (--length);
      }
    }

    /* Get device signature bytes  */
    else if(ch == STK_READ_SIGN) {
      // READ SIGN - return what Avrdude wants to hear
      verifySpace();
      putch(SIGNATURE_0);
      putch(SIGNATURE_1);
      putch(SIGNATURE_2);
    }
    else if (ch == STK_LEAVE_PROGMODE) { /* 'Q' */
      // Adaboot no-wait mod
      watchdogConfig(WATCHDOG_64MS);  // start the sketch soon (it was 1 s)
      verifySpace();
    }
    else {
      // This covers the response to commands like STK_ENTER_PROGMODE
      verifySpace();
    }
    putch(STK_OK);
  }
}

void putch(char ch) {
#ifndef SOFT_UART
  while (!(UART_SRA & _BV(UDRE0)));
  UART_UDR = ch;
#else
  __asm__ __volatile__ (
    "   com %[ch]\n" // ones complement, carry set
    "   sec\n"
    "1: brcc 2f\n"
    "   cbi %[uartPort],%[uartBit]\n"
    "   rjmp 3f\n"
    "2: sbi %[uartPort],%[uartBit]\n"
    "   nop\n"
    "3: rcall uartDelay\n"
    "   rcall uartDelay\n"
    "   lsr %[ch]\n"
    "   dec %[bitcnt]\n"
    "   brne 1b\n"
    :
    :
      [bitcnt] "d" (10),
      [ch] "r" (ch),
      [uartPort] "I" (_SFR_IO_ADDR(UART_PORT)),
      [uartBit] "I" (UART_TX_BIT)
    :
      "r25"
  );
#endif
}

uint8_t getch(void) {
  uint8_t ch;

  // First the bytes kept while the LED flashed
  ch = GPIOR2;
  if (ch != GPIOR1) {
    GPIOR2 = ch + 1;
    return rxq[ch & RXQ_MASK];
  }

#ifdef LED_DATA_FLASH
  LED_PORT ^= _BV(LED);
#endif

#ifdef SOFT_UART
  __asm__ __volatile__ (
    "1: sbic  %[uartPin],%[uartBit]\n"  // Wait for start edge
    "   rjmp  1b\n"
    "   rcall uartDelay\n"          // Get to middle of start bit
    "2: rcall uartDelay\n"              // Wait 1 bit period
    "   rcall uartDelay\n"              // Wait 1 bit period
    "   clc\n"
    "   sbic  %[uartPin],%[uartBit]\n"
    "   sec\n"
    "   dec   %[bitCnt]\n"
    "   breq  3f\n"
    "   ror   %[ch]\n"
    "   rjmp  2b\n"
    "3:\n"
    :
      [ch] "=r" (ch)
    :
      [bitCnt] "d" (9),
      [uartPin] "I" (_SFR_IO_ADDR(UART_PIN)),
      [uartBit] "I" (UART_RX_BIT)
    :
      "r25"
);
#else
  while(!(UART_SRA & _BV(RXC0)))
    ;
  if (!(UART_SRA & _BV(FE0))) {
      /*
       * A Framing Error indicates (probably) that something is talking
       * to us at the wrong bit rate.  Assume that this is because it
       * expects to be talking to the application, and DON'T reset the
       * watchdog.  This should cause the bootloader to abort and run
       * the application "soon", if it keeps happening.  (Note that we
       * don't care that an invalid char is returned...)
       */
    watchdogReset();
  }
  
  ch = UART_UDR;
#endif

#ifdef LED_DATA_FLASH
  LED_PORT ^= _BV(LED);
#endif

  return ch;
}

#ifdef SOFT_UART
// AVR305 equation: #define UART_B_VALUE (((F_CPU/BAUD_RATE)-23)/6)
// Adding 3 to numerator simulates nearest rounding for more accurate baud rates
#define UART_B_VALUE (((F_CPU/BAUD_RATE)-20)/6)
#if UART_B_VALUE > 255
#error Baud rate too slow for soft UART
#endif

void uartDelay() {
  __asm__ __volatile__ (
    "ldi r25,%[count]\n"
    "1:dec r25\n"
    "brne 1b\n"
    "ret\n"
    ::[count] "M" (UART_B_VALUE)
  );
}
#endif

void getNch(uint8_t count) {
  do getch(); while (--count);
  verifySpace();
}

void verifySpace() {
  if (getch() != CRC_EOP) {
    watchdogConfig(WATCHDOG_64MS);    // shorten WD timeout
    while (1)			      // and busy-loop so that WD causes
      ;				      //  a reset and app start.
  }
  putch(STK_INSYNC);
}

#if LED_START_FLASHES > 0
// count is 4 times the number of LED toggles. Timer 1 overflows every
// 65536 * 8 / F_CPU = 16.4 ms, and the LED toggles every 4 overflows.
void flash_led(uint8_t count) {
  do {
    TIFR1 = _BV(TOV1);
    while(!(TIFR1 & _BV(TOV1)))
      pollRx();
    if (!(count & 3))
      LED_PORT ^= _BV(LED);
    watchdogReset();
  } while (--count);
}
#endif

// Measure the first byte if it is starting, unless that was done already.
// Once measured, keep the bytes that arrive.
void pollRx(void) {
  if (!(GPIOR0 & 1)) {
    if (!(RX_PIN & _BV(RX_BIT)))
      autobaud();
  } else if (UART_SRA & _BV(RXC0)) {
    uint8_t i = GPIOR1;
    rxq[i & RXQ_MASK] = UART_UDR;
    GPIOR1 = i + 1;
  }
}

/*
 * Autobaud. Called when RX has just gone low: the start bit of the first
 * byte. Timer 1 (F_CPU/8) measures from that falling edge to the next one:
 *   '0' (0x30, STK_GET_SYNC): 5 bits low, 2 high: 7 bits.
 *   ' ' (0x20, the CRC_EOP that follows): 6 low, 1 high: 7 bits. With urclock
 *   a missed first byte still syncs; with -c arduino the next '0' fails
 *   verifySpace(), so that sync is lost and avrdude retries.
 *   0x1c (avrdude -c urclock -p lgt8f328p): 3 low, 3 high: 6 bits.
 * The ratio of low to high tells 0x1c from the others.
 * With U2X, UBRR = F_CPU / (8 * baud) - 1 = ticks per bit - 1.
 * A wrong value (noise at reset, another byte) gives framing errors or
 * bad commands: verifySpace() then fails and the watchdog starts the sketch.
 */
void autobaud(void) {
  uint16_t low, t, ubrr;
  uint8_t bits;

  // The falling edge was some cycles ago (see AUTOBAUD_LATENCY).
  TCNT1 = AUTOBAUD_LATENCY;
  while (!(RX_PIN & _BV(RX_BIT)));
  low = TCNT1;
  while (RX_PIN & _BV(RX_BIT));
  t = TCNT1;
  bits = 7;
  if (low < (t - low) + ((t - low) >> 1))  // low < 1.5 * high
    bits = 6;
  ubrr = 0xffff;  // round(t / bits) - 1
  for (t += bits / 2; t >= bits; t -= bits)
    ubrr++;
  // Wait for the stop bit, so the UART starts at the next start bit.
  while (!(RX_PIN & _BV(RX_BIT)));
  UART_SRA = _BV(U2X0);
  UBRR0H = ubrr >> 8;
  UART_SRL = ubrr;
  UART_SRB = _BV(RXEN0) | _BV(TXEN0);
  GPIOR0 = 1;  // measured (0 after reset)
}

// Watchdog functions. These are only safe with interrupts turned off.
void watchdogReset() {
  __asm__ __volatile__ (
    "wdr\n"
  );
}

void watchdogConfig(uint8_t x) {
#if 1
  WDTCSR = _BV(WDCE) | _BV(WDE);
  WDTCSR = x;
#endif
}

void appStart(uint8_t rstFlags) {
  // save the reset flags in the designated register
  //  This can be saved in a main program by putting code in .init0 (which
  //  executes before normal c init code) to save R2 to a global variable.
  __asm__ __volatile__ ("mov r2, %0\n" :: "r" (rstFlags));

  watchdogConfig(WATCHDOG_OFF);
  __asm__ __volatile__ (
#ifdef VIRTUAL_BOOT_PARTITION
    // Jump to the vector that holds the sketch's reset jump: vector 26 if
    // it holds a jmp (0c 94 xx xx: testing the 0x94 is enough), else the
    // WDT vector. See APP_VECT_NEW.
    "ldi r30, %[hi]\n"
    "clr r31\n"
    "lpm r24, Z\n"
    "ldi r30, %[old]\n"
    "cpi r24, 0x94\n"
    "brne 1f\n"
    "ldi r30, %[new]\n"
    "1:\n"
#else
    // Jump to RST vector
    "clr r30\n"
    "clr r31\n"
#endif
    "ijmp\n"
#ifdef VIRTUAL_BOOT_PARTITION
    :: [hi] "M" (APP_VECT_NEW + 1), [old] "M" (APP_VECT_OLD / 2), [new] "M" (APP_VECT_NEW / 2)
#endif
  );
}
