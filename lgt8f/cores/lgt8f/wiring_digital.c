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
#define LGT_PWM(tccr, com, ocr, wide) \
	{ (uint8_t)(uint16_t)&(tccr), _BV(com), (uint8_t)(uint16_t)&(ocr), wide }
const lgt_pwm_t lgt_pwm_PGM[] PROGMEM = {
	LGT_PWM(TCCR0A, COM0A1, OCR0A, 0),	// TIMER0A
	LGT_PWM(TCCR0A, COM0B1, OCR0B, 0),	// TIMER0B
	LGT_PWM(TCCR1A, COM1A1, OCR1AL, 1),	// TIMER1A
	LGT_PWM(TCCR1A, COM1B1, OCR1BL, 1),	// TIMER1B
	{ 0, 0, 0, 0 }, { 0, 0, 0, 0 },		// TIMER1C, TIMER2: none
	LGT_PWM(TCCR2A, COM2A1, OCR2A, 0),	// TIMER2A
	LGT_PWM(TCCR2A, COM2B1, OCR2B, 0),	// TIMER2B
#if defined(__LGT8FX8P__)
	LGT_PWM(TCCR3A, COM3A1, OCR3AL, 1),	// TIMER3A
	LGT_PWM(TCCR3A, COM3B1, OCR3BL, 1),	// TIMER3B
	LGT_PWM(TCCR3A, COM3C1, OCR3CL, 1),	// TIMER3C
#endif
};
typedef char lgt_check_pwm_table[sizeof(lgt_pwm_PGM) / sizeof(lgt_pwm_t) == LGT_PWM_LAST - TIMER0A + 1 ? 1 : -1];

const lgt_pwm_t *lgt_pwm_channel(uint8_t timer)
{
	if (timer < TIMER0A || timer > LGT_PWM_LAST) return 0;
	const lgt_pwm_t *e = &lgt_pwm_PGM[timer - TIMER0A];
	return pgm_read_byte(&e->tccr) ? e : 0;
}

static void turnOffPWM(uint8_t timer)
{
	const lgt_pwm_t *e = lgt_pwm_channel(timer);
	if (!e) return;
	volatile uint8_t *tccr = (volatile uint8_t *)(uint16_t)pgm_read_byte(&e->tccr);
	uint8_t oldSREG = SREG;
	cli();
	*tccr &= ~pgm_read_byte(&e->com);
#if defined(__LGT8FX8P__) && !defined(__LGT8FX8P48__)
	// QFP32 / SSOP20: D1 and D2 are driven from PF1/PF2 while timer 3 runs on
	// them (see analogWrite): give the pin back to PD1/PD2.
	if (timer == TIMER3A && (DDRF & _BV(DDF1))) { DDRF &= ~_BV(DDF1); DDRD |= _BV(DDD1); }
	if (timer == TIMER3B && (DDRF & _BV(DDF2))) { DDRF &= ~_BV(DDF2); DDRD |= _BV(DDD2); }
#endif
	SREG = oldSREG;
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
