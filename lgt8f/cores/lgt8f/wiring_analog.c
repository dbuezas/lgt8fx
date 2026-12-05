/*
  wiring_analog.c - analog input and output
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

#include "wiring_private.h"
#include "pins_arduino.h"

uint8_t analog_resbit = 2;
uint8_t analog_resdir = 1;
uint8_t analog_reference = DEFAULT;

#if defined(__LGT8F__)
void analogReadResolution(uint8_t res)
{
	// analogRead() returns an int (16 bits on AVR): 16-bit results above
	// 32767 came out negative, so 15 bits is the most it can return.
	if(res > 15) res = 15;

	if(res > 12) {
		analog_resbit = res - 12;
		analog_resdir = 0;
	} else {
		analog_resbit = 12 - res;
		analog_resdir = 1;
	}	
}
#endif

void analogReference(uint8_t mode)
{
	// can't actually set the register here because the default setting
	// will connect AVCC and the AREF pin, which would cause a short if
	// there's something connected to AREF.
	analog_reference = mode;

#if defined(__LGT8FX8E__) || defined(__LGT8FX8P__)
	#if defined(__LGT8FX8E__)
	if(analog_reference == INTERNAL2V56) {
		VCAL = VCAL2;
	} else {
		VCAL = _VCAL_1_;
	}
	#else
	// set analog reference for ADC/DAC
	cbi(ADCSRD, REFS2);
	if(analog_reference == EXTERNAL) {
		DACON = (DACON & 0x0C) | 0x1;
		if((PMX2 & 0x2) == 0x2) {
			LGT_TIMED_WRITE(PMX2, PMX2 & 0xfd);
		}
	} else if(analog_reference == DEFAULT) {
		DACON &= 0x0C;
	} else {
		DACON = (DACON & 0x0C) | 0x2;
		if(analog_reference == INTERNAL2V048) {
			VCAL = VCAL2;	// 2.048V
		} else if(analog_reference == INTERNAL4V096) {
			sbi(ADCSRD, REFS2);
			VCAL = VCAL3;	// 4.096V
		} else	{
			VCAL = VCAL1;	// 1.024V
		}
	}
	#endif

	ADMUX = (analog_reference << 6);
#endif
}

static uint16_t adcRead(void)
{
//	volatile uint8_t tmp = 0;

	// start the conversion
	sbi(ADCSRA, ADSC);

	// ADSC is cleared when the conversion finishes
	while (bit_is_set(ADCSRA, ADSC));

	// read low byte firstly to cause high byte lock.
//	tmp = ADCL;
//	return (ADCH << 8) | tmp;
	return ADC;
}

static int __analogRead(uint8_t pin)
{
	uint16_t pVal;
#if defined(__LGT8FX8P__)
	uint16_t nVal;
	
	// enable/disable internal 1/5VCC channel
	ADCSRD &= 0xf0;
	if(pin == V5D1 || pin == V5D4 || pin == VCCM) { 
		ADCSRD |= 0x06;
	}	
#endif

#if defined(analogPinToChannel)
#if defined(__AVR_ATmega32U4__)
	if (pin >= 18) pin -= 18; // allow for channel or pin numbers
#endif
	pin = analogPinToChannel(pin);
#elif defined(__AVR_ATmega1280__) || defined(__AVR_ATmega2560__)
	if (pin >= 54) pin -= 54; // allow for channel or pin numbers
#elif defined(__AVR_ATmega32U4__)
	if (pin >= 18) pin -= 18; // allow for channel or pin numbers
#elif defined(__AVR_ATmega1284__) || defined(__AVR_ATmega1284P__) || defined(__AVR_ATmega644__) || defined(__AVR_ATmega644A__) || defined(__AVR_ATmega644P__) || defined(__AVR_ATmega644PA__)
	if (pin >= 24) pin -= 24; // allow for channel or pin numbers
#elif defined(__LGT8F__)
	// A pin number (A0 = 14 ...) or an internal channel name (V5D1, IVREF,
	// ...) is channel pin - 14. Below 14, pin is the analog input number n
	// of An: A8-A11 are channels 9-12 (8 is 1/5 VCC), so map it like A8-A11.
	if (pin < 14) {
		int8_t d = analogInputToDigitalPin(pin);
		if (d < 0) return 0;	// no such analog input on this chip
		pin = d;
	}
	pin -= 14;
#else
	if (pin >= 14) pin -= 14; // allow for channel or pin numbers
#endif

#if defined(ADCSRB) && defined(MUX5)
	// the MUX5 bit of ADCSRB selects whether we're reading from channels
	// 0 to 7 (MUX5 low) or 8 to 15 (MUX5 high).
	ADCSRB = (ADCSRB & ~(1 << MUX5)) | (((pin >> 3) & 0x01) << MUX5);
#endif
  
	// set the analog reference (high two bits of ADMUX) and select the
	// channel (low 4 bits).  this also sets ADLAR (left-adjust result)
	// to 0 (the default).
#if defined(ADMUX)
#if defined(__AVR_ATtiny25__) || defined(__AVR_ATtiny45__) || defined(__AVR_ATtiny85__)
	ADMUX = (analog_reference << 4) | (pin & 0x07);
#else
  #if defined(__LGT8F__)
    #if defined(__LGT8FX8E__)
	if (( pin >= 9 && pin <= 12 ) || ( pin >= 16 )) return 0;   // invalid ADMUX selection in LGT8F328D
    #endif
	ADMUX = (analog_reference << 6) | (pin & 0x1f);
  #else
	ADMUX = (analog_reference << 6) | (pin & 0x07);
  #endif
#endif
#endif

	// without a delay, we seem to read from the wrong channel
	//delay(1);

#if defined(ADCSRA) && defined(ADCL)
	#if defined(__LGT8FX8P__)
	sbi(ADCSRC, SPN);
	nVal = adcRead();
	cbi(ADCSRC, SPN);
	#endif
	
	pVal = adcRead();

	#if defined(__LGT8FX8P__)
	pVal = (pVal + nVal) >> 1;
	#endif
#else
	// we dont have an ADC, return 0
	pVal = 0;
#endif

	// gain-error correction
#if defined(__LGT8FX8E__)
//	pVal -= (pVal >> 5);
	pVal -= 0;
#elif defined(__LGT8FX8P__)
	pVal -= (pVal >> 7);
#endif
	// standard device from atmel
	return pVal;
}

int analogRead(uint8_t pin)
{
#if defined(__LGT8F__)
	if(analog_resbit == 0)
		return __analogRead(pin);

	if(analog_resdir == 1) {
		return __analogRead(pin) >> analog_resbit;
	} else {
		return __analogRead(pin) << analog_resbit;
	}
#else
	return __analogRead(pin);
#endif
	
}

// Right now, PWM output only works on the pins with
// hardware support.  These are defined in the appropriate
// pins_*.c file.  For the rest of the pins, we default
// to digital output.

void analogWrite(uint8_t pin, int val)
{
	uint8_t timer = digitalPinToTimer(pin);

#if defined(__LGT8FX8E__) || defined(__LGT8FX8P__)
	// DAC output (pinMode(pin, ANALOG) turns the DAC on): any value, 0 and
	// 255 too
	if (timer == LGTDAO0) { DAL0 = val; return; }
#endif
#if defined(__LGT8FX8E__)
	if (timer == LGTDAO1) { DAL1 = val; return; }
#endif

	// Like Wiring, analogWrite() makes the pin an output.
	pinMode(pin, OUTPUT);

	const lgt_pwm_t *e = lgt_pwm_channel(timer);
	if (!e || val <= 0 || val >= 255) {
		// 0 (or less) and 255 (or more) are plain LOW and HIGH (this also
		// turns the PWM off); a pin without PWM is LOW below 128
		digitalWrite(pin, val < 128 ? LOW : HIGH);
		return;
	}

	volatile uint8_t *ocr = (volatile uint8_t *)(uint16_t)pgm_read_byte(&e->ocr);
	volatile uint8_t *tccr = (volatile uint8_t *)(uint16_t)pgm_read_byte(&e->tccr);
	uint8_t oldSREG = SREG;
	cli();
	if (pgm_read_byte(&e->wide)) ocr[1] = 0;	// 16-bit OCR: high byte first
	*ocr = val;
	*tccr |= pgm_read_byte(&e->com);
#if defined(__LGT8FX8P__)
	// Timer 3 outputs are PF1-PF3. On the QFP32 and SSOP20, PF1/PF2 share the
	// D1/D2 pins: PF drives the pin and PD1/PD2 become inputs.
	if (timer >= TIMER3A) {
		uint8_t f = timer == TIMER3A ? _BV(DDF1) : timer == TIMER3B ? _BV(DDF2) : _BV(DDF3);
#if !defined(__LGT8FX8P48__)
		if (timer != TIMER3C) DDRD &= ~(f);	// PF1/PF2 are bits 1/2, like PD1/PD2
#endif
		DDRF |= f;
	}
#endif
	SREG = oldSREG;
}

