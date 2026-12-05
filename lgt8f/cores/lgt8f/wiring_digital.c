/*
  wiring_digital.c - digital input and output functions
  Part of Arduino - http://www.arduino.cc/

  Copyright (c) 2005-2006 David A. Mellis

  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.

  This library is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
  Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General
  Public License along with this library; if not, write to the
  Free Software Foundation, Inc., 59 Temple Place, Suite 330,
  Boston, MA  02111-1307  USA

  Modified 28 September 2010 by Mark Sproul
*/

#define ARDUINO_MAIN
// the real functions, not the inline ones of Arduino.h
#define LGT_DIGITAL_OUT_OF_LINE
#include "wiring_private.h"
#include "pins_arduino.h"

__attribute__((noinline)) void __lgt_pinMode(uint8_t pin, uint8_t mode)
{
	uint8_t bit = digitalPinToBitMask(pin);
	uint8_t port = digitalPinToPort(pin);
	volatile uint8_t *reg, *out;

#if defined(__LGT8FX8E__)
	if(mode == ANALOG) {
		if(pin == DAC0) {
			LGT_TIMED_WRITE(IOCR, IOCR | 0x08);
			ACSR |= 0x40;		
		} else if(pin == DAC1) {
			LGT_TIMED_WRITE(IOCR, IOCR | 0x10);
			AC1SR |= 0x40;
		}
	}
#elif defined(__LGT8FX8P__)
	if((mode == ANALOG) && (pin == DAC0)) { // enable DAC
		DACON |= 0xC;
	} else if(pin == DAC0) {
		DACON &= ~0x0C;	// DAC off, keep the reference (DAVS 11 would turn it off too)
	} else if(pin == PIN_PE0 || pin == PIN_PE2) {
		// disable SWD/SWC for E0/E2: SWDD changes only when written twice
		// within 4 cycles, so hold interrupts off in between
		uint8_t oldSREG = SREG;
		cli();
		MCUSR = 0xff;
		MCUSR = 0xff;
		SREG = oldSREG;
	} else if(pin == PIN_PE6) {
		LGT_TIMED_WRITE(PMX2, PMX2 | 0x2);	// enable PE6 for GPIO
	}
#endif

	if (port == NOT_A_PIN) return;

#if defined(__LGT8FX8P__) && !defined(__LGT8FX8P48__)
	// On the QFP32 and SSOP20, analogWrite(1 or 2) drives the pin from PF1/PF2
	// (timer 3) with PD1/PD2 as input. OUTPUT keeps the PWM running, as on an
	// ATmega (and analogWrite calls pinMode(OUTPUT) each time): PD1/PD2 must
	// not drive the pin too. Any other mode gives the pin back to PD1/PD2.
	if (pin == 1 || pin == 2) {
		uint8_t fbit = pin == 1 ? _BV(DDF1) : _BV(DDF2);
		if (DDRF & fbit) {
			if (mode == OUTPUT) return;
			uint8_t oldSREG = SREG;
			cli();
			TCCR3A &= pin == 1 ? ~_BV(COM3A1) : ~_BV(COM3B1);
			DDRF &= ~fbit;
			SREG = oldSREG;
		}
	}
#endif

	// JWS: can I let the optimizer do this?
	reg = portModeRegister(port);
	out = portOutputRegister(port);

	if (mode == INPUT) { 
		uint8_t oldSREG = SREG;
                cli();
		*reg &= ~bit;
		*out &= ~bit;
		SREG = oldSREG;
	} else if (mode == INPUT_PULLUP) {
		uint8_t oldSREG = SREG;
                cli();
		*reg &= ~bit;
		*out |= bit;
		SREG = oldSREG;
	} else if (mode == ANALOG) {
		// Analog input (ADC, comparator) or DAC output: high impedance, no
		// pull-up. The DAC drives its pin only while the port does not: as
		// an output, the pin pulls the DAC output to its PORT level.
		uint8_t oldSREG = SREG;
		cli();
		*reg &= ~bit;
		*out &= ~bit;
		SREG = oldSREG;
	} else if(LGT_NOT_DACO(pin) || (mode == OUTPUT)) {
		uint8_t oldSREG = SREG;
                cli();
		*reg |= bit;
		SREG = oldSREG;
	}
}

// Forcing this inline keeps the callers from having to push their own stuff
// on the stack. It is a good performance win and only takes 1 more byte per
// user than calling. (It will take more bytes on the 168.)
//
// But shouldn't this be moved into pinMode? Seems silly to check and do on
// each digitalread or write.
//
// Mark Sproul:
// - Removed inline. Save 170 bytes on atmega1280
// - changed to a switch statment; added 32 bytes but much easier to read and maintain.
// - Added more #ifdefs, now compiles for atmega645
//
//static inline void turnOffPWM(uint8_t timer) __attribute__ ((always_inline));
//static inline void turnOffPWM(uint8_t timer)
static void turnOffPWM(uint8_t timer)
{
	switch (timer)
	{
		#if defined(TCCR1A) && defined(COM1A1)
		case TIMER1A:   cbi(TCCR1A, COM1A1);    break;
		#endif
		#if defined(TCCR1A) && defined(COM1B1)
		case TIMER1B:   cbi(TCCR1A, COM1B1);    break;
		#endif
		#if defined(TCCR1A) && defined(COM1C1)
		case TIMER1C:   cbi(TCCR1A, COM1C1);    break;
		#endif
		
		#if defined(TCCR2) && defined(COM21)
		case  TIMER2:   cbi(TCCR2, COM21);      break;
		#endif
		
		#if defined(TCCR0A) && defined(COM0A1)
		case  TIMER0A:  cbi(TCCR0A, COM0A1);    break;
		#endif
		
		#if defined(TCCR0A) && defined(COM0B1)
		case  TIMER0B:  cbi(TCCR0A, COM0B1);    break;
		#endif
		#if defined(TCCR2A) && defined(COM2A1)
		case  TIMER2A:  cbi(TCCR2A, COM2A1);    break;
		#endif
		#if defined(TCCR2A) && defined(COM2B1)
		case  TIMER2B:  cbi(TCCR2A, COM2B1);    break;
		#endif
		
		#if defined(TCCR3A) && defined(COM3A1)
		case  TIMER3A:  cbi(TCCR3A, COM3A1);
				#if !defined(__LGT8FX8P48__)
				// SSOP20+LQFP32 share a common pin for D1(digital)+F1(timer3a), but uses analogWrite(D1)
				// if timer via F1 was connected to pin, switch roles: revert F1 to input and D1 to output
				if (DDRF&(1<<DDF1)) { cbi(DDRF,DDF1); sbi(DDRD,DDD1); };
				#endif
				break;
		#endif
		#if defined(TCCR3A) && defined(COM3B1)
		case  TIMER3B:  cbi(TCCR3A, COM3B1); 
				#if !defined(__LGT8FX8P48__)
				// SSOP20+LQFP32 share a common pin for D2(digital)+F2(timer3b), but uses analogWrite(D2)
				// if timer via F2 was connected to pin, switch roles: revert F2 to input and D2 to output
				if (DDRF&(1<<DDF2)) { cbi(DDRF,DDF2); sbi(DDRD,DDD2); };
				#endif
				break;
		#endif
		#if defined(TCCR3A) && defined(COM3C1)
		case  TIMER3C:  cbi(TCCR3A, COM3C1);    break;
		#endif

		#if defined(TCCR4A) && defined(COM4A1)
		case  TIMER4A:  cbi(TCCR4A, COM4A1);    break;
		#endif					
		#if defined(TCCR4A) && defined(COM4B1)
		case  TIMER4B:  cbi(TCCR4A, COM4B1);    break;
		#endif
		#if defined(TCCR4A) && defined(COM4C1)
		case  TIMER4C:  cbi(TCCR4A, COM4C1);    break;
		#endif			
		#if defined(TCCR4C) && defined(COM4D1)
		case TIMER4D:	cbi(TCCR4C, COM4D1);	break;
		#endif			
			
		#if defined(TCCR5A)
		case  TIMER5A:  cbi(TCCR5A, COM5A1);    break;
		case  TIMER5B:  cbi(TCCR5A, COM5B1);    break;
		case  TIMER5C:  cbi(TCCR5A, COM5C1);    break;
		#endif
	}
}

void __lgt_digitalWrite(uint8_t pin, uint8_t val)
{
	uint8_t timer = digitalPinToTimer(pin);
	uint8_t bit = digitalPinToBitMask(pin);
	uint8_t port = digitalPinToPort(pin);
	volatile uint8_t *out;

	if (port == NOT_A_PIN) return;

	// If the pin that support PWM output, we need to turn it off
	// before doing a digital write.
	if (timer != NOT_ON_TIMER) turnOffPWM(timer);

	out = portOutputRegister(port);

	uint8_t oldSREG = SREG;
	cli();

	if (val == LOW) {
		*out &= ~bit;
	} else {
		*out |= bit;
	}

	SREG = oldSREG;
}

int __lgt_digitalRead(uint8_t pin)
{
	uint8_t timer = digitalPinToTimer(pin);
	uint8_t bit = digitalPinToBitMask(pin);
	uint8_t port = digitalPinToPort(pin);

	if (port == NOT_A_PIN) return LOW;

	// If the pin that support PWM output, we need to turn it off
	// before getting a digital reading.
	if (timer != NOT_ON_TIMER) turnOffPWM(timer);

	if (*portInputRegister(port) & bit) return HIGH;
	return LOW;
}

// pinMode, digitalWrite and digitalRead as real symbols (function pointers, and
// code built without Arduino.h's inline versions)
void pinMode(uint8_t pin, uint8_t mode) __attribute__((alias("__lgt_pinMode")));
void digitalWrite(uint8_t pin, uint8_t val) __attribute__((alias("__lgt_digitalWrite")));
int digitalRead(uint8_t pin) __attribute__((alias("__lgt_digitalRead")));

void digitalToggle(uint8_t pin)
{
#if defined(__LGT8FX8P__)
	uint8_t bit = digitalPinToBitMask(pin);
	uint8_t port = digitalPinToPort(pin);

	if (port == NOT_A_PIN) return;

	// Writing 1 to a PINx bit toggles the PORTx bit.
	*portInputRegister(port) = bit;
#elif defined(__LGT8FX8E__)
	if(digitalRead(pin) == LOW) {
		digitalWrite(pin, HIGH);
	} else {
		digitalWrite(pin, LOW);
	}
#endif
}
