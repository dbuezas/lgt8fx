/*
  wiring.c - Partial implementation of the Wiring API for the ATmega8.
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
*/

#include "wiring_private.h"

// Timer0 runs at F_CPU/64 and overflows every 256 ticks (64 * 256 = 16384
// clock cycles). The time per overflow and per tick, as exact fractions:
//   milliseconds per overflow = 16384000 / F_CPU
//   microseconds per tick     = 64000000 / F_CPU
// The numerators only have the prime factors 2 and 5, so the fractions are
// reduced with the powers of 2 and 5 that divide F_CPU (T0_F2, T0_F5 below).
// This keeps millis() and micros() exact for every clock, also for clocks
// that are not a whole number of MHz (12 / 2^n MHz) and custom F_CPU values.
#if   (F_CPU) % 131072 == 0
#define T0_F2 131072UL
#elif (F_CPU) % 65536 == 0
#define T0_F2 65536UL
#elif (F_CPU) % 32768 == 0
#define T0_F2 32768UL
#elif (F_CPU) % 16384 == 0
#define T0_F2 16384UL
#elif (F_CPU) % 8192 == 0
#define T0_F2 8192UL
#elif (F_CPU) % 4096 == 0
#define T0_F2 4096UL
#elif (F_CPU) % 2048 == 0
#define T0_F2 2048UL
#elif (F_CPU) % 1024 == 0
#define T0_F2 1024UL
#elif (F_CPU) % 512 == 0
#define T0_F2 512UL
#elif (F_CPU) % 256 == 0
#define T0_F2 256UL
#elif (F_CPU) % 128 == 0
#define T0_F2 128UL
#elif (F_CPU) % 64 == 0
#define T0_F2 64UL
#elif (F_CPU) % 32 == 0
#define T0_F2 32UL
#elif (F_CPU) % 16 == 0
#define T0_F2 16UL
#elif (F_CPU) % 8 == 0
#define T0_F2 8UL
#elif (F_CPU) % 4 == 0
#define T0_F2 4UL
#elif (F_CPU) % 2 == 0
#define T0_F2 2UL
#else
#define T0_F2 1UL
#endif
#if   (F_CPU) % 15625 == 0
#define T0_F5 15625UL
#elif (F_CPU) % 3125 == 0
#define T0_F5 3125UL
#elif (F_CPU) % 625 == 0
#define T0_F5 625UL
#elif (F_CPU) % 125 == 0
#define T0_F5 125UL
#elif (F_CPU) % 25 == 0
#define T0_F5 25UL
#elif (F_CPU) % 5 == 0
#define T0_F5 5UL
#else
#define T0_F5 1UL
#endif
// gcd(16384000, F_CPU) and gcd(64000000, F_CPU)
#define T0_GCD_MS (T0_F2 * (T0_F5 < 125 ? T0_F5 : 125UL))
#define T0_GCD_US ((T0_F2 < 4096 ? T0_F2 : 4096UL) * T0_F5)

// Each overflow adds MILLIS_INC + FRACT_INC / FRACT_MAX milliseconds.
// (32 MHz: 0 + 64/125, 16 MHz: 1 + 3/125, 12 MHz: 1 + 137/375.)
#define FRACT_MAX  ((F_CPU) / T0_GCD_MS)
#define T0_MS_NUM  (16384000UL / T0_GCD_MS)
#define MILLIS_INC (T0_MS_NUM / FRACT_MAX)
#define FRACT_INC  (T0_MS_NUM % FRACT_MAX)

// One tick is T0_US_NUM / T0_US_DEN microseconds, and one unit of
// timer0_fract (1/FRACT_MAX ms) is T0_FR_NUM / T0_US_DEN microseconds.
#define T0_US_DEN  ((F_CPU) / T0_GCD_US)
#define T0_US_NUM  (64000000UL / T0_GCD_US)
#define T0_FR_NUM  (1000UL * T0_GCD_MS / T0_GCD_US)

// The smallest type that holds timer0_fract + FRACT_INC (uint8_t at 32 and
// 16 MHz, so the ISR stays as it was there).
#if FRACT_MAX + FRACT_INC <= 0x100
typedef uint8_t t0_fract_t;
#elif FRACT_MAX + FRACT_INC <= 0x10000
typedef uint16_t t0_fract_t;
#else
typedef uint32_t t0_fract_t;
#endif

volatile unsigned long timer0_overflow_count = 0;
volatile unsigned long timer0_millis = 0;
static t0_fract_t timer0_fract = 0;

#if defined(TIM0_OVF_vect)
ISR(TIM0_OVF_vect)
#else
ISR(TIMER0_OVF_vect)
#endif
{
	// copy these to local variables so they can be stored in registers
	// (volatile variables must be read from memory on every access)
	unsigned long m = timer0_millis;
	t0_fract_t f = timer0_fract;

	m += MILLIS_INC;
	f += FRACT_INC;
	if (f >= FRACT_MAX) {
		f -= FRACT_MAX;
		m += 1;
	}

	timer0_fract = f;
	timer0_millis = m;
	timer0_overflow_count++;
}

unsigned long millis()
{
	unsigned long m;
	uint8_t oldSREG = SREG;

	// disable interrupts while we read timer0_millis or we might get an
	// inconsistent value (e.g. in the middle of a write to timer0_millis)
	cli();
	m = timer0_millis;
	SREG = oldSREG;

	return m;
}

#if defined(TIFR0)
#define T0_TOV_PENDING() (TIFR0 & _BV(TOV0))
#else
#define T0_TOV_PENDING() (TIFR & _BV(TOV0))
#endif
#if defined(TCNT0)
#define T0_COUNT TCNT0
#elif defined(TCNT0L)
#define T0_COUNT TCNT0L
#else
#error TIMER 0 not defined
#endif

#if T0_US_DEN == 1
// A tick is a whole number of microseconds (32, 16, 8, 4, 2, 1, 0.5 and
// 0.25 MHz): count ticks since start and multiply.
unsigned long micros() {
	unsigned long m;
	uint8_t oldSREG = SREG, t;

	cli();
	m = timer0_overflow_count;
	t = T0_COUNT;
	if (T0_TOV_PENDING() && (t < 255))
		m++;
	SREG = oldSREG;

	return ((m << 8) + t) * T0_US_NUM;
}
#else
// A tick is not a whole number of microseconds (12, 6, 3, 1.5, 0.75 and
// 0.375 MHz, and odd custom clocks). Start from the exact time that
// millis() keeps (timer0_millis + timer0_fract / FRACT_MAX ms) and add the
// ticks since the last overflow. This wraps around cleanly at 2^32 us, like
// the code above, and agrees with millis().
unsigned long micros() {
	unsigned long m;
	uint32_t f;
	uint8_t oldSREG = SREG, t;

	cli();
	m = timer0_millis;
	f = timer0_fract;
	t = T0_COUNT;
	if (T0_TOV_PENDING() && (t < 255)) {
		m += MILLIS_INC;
		f += FRACT_INC;
	}
	SREG = oldSREG;

	// f < FRACT_MAX + FRACT_INC, t < 256. Microseconds after m whole
	// milliseconds: (f * T0_FR_NUM + t * T0_US_NUM) / T0_US_DEN, rounded
	// down.
#define T0_SUB_MAX ((FRACT_MAX + FRACT_INC) * T0_FR_NUM + 255UL * T0_US_NUM)
#define T0_REM_MAX ((FRACT_MAX + FRACT_INC) * (T0_FR_NUM % T0_US_DEN) + 255UL * (T0_US_NUM % T0_US_DEN))
#if T0_SUB_MAX <= 0xFFFF
#define T0_DIV_XMAX T0_SUB_MAX
#else
#define T0_DIV_XMAX T0_REM_MAX
#endif
	// The division is done as a multiply when it is exact for every value
	// up to T0_DIV_XMAX: x / d == (x * M) >> K, with M = ceil(2^K / d) and
	// K = 16 + floor(log2(d)), if (M * d - 2^K) * T0_DIV_XMAX < 2^K.
	// (12 MHz and its divisions: d = 3, M = 0xAAAB, K = 17.)
#if   T0_US_DEN >= 32768
#define T0_DIV_K 31
#elif T0_US_DEN >= 16384
#define T0_DIV_K 30
#elif T0_US_DEN >= 8192
#define T0_DIV_K 29
#elif T0_US_DEN >= 4096
#define T0_DIV_K 28
#elif T0_US_DEN >= 2048
#define T0_DIV_K 27
#elif T0_US_DEN >= 1024
#define T0_DIV_K 26
#elif T0_US_DEN >= 512
#define T0_DIV_K 25
#elif T0_US_DEN >= 256
#define T0_DIV_K 24
#elif T0_US_DEN >= 128
#define T0_DIV_K 23
#elif T0_US_DEN >= 64
#define T0_DIV_K 22
#elif T0_US_DEN >= 32
#define T0_DIV_K 21
#elif T0_US_DEN >= 16
#define T0_DIV_K 20
#elif T0_US_DEN >= 8
#define T0_DIV_K 19
#elif T0_US_DEN >= 4
#define T0_DIV_K 18
#elif T0_US_DEN >= 2
#define T0_DIV_K 17
#endif
#define T0_DIV_M (((1UL << T0_DIV_K) + T0_US_DEN - 1) / T0_US_DEN)
#if T0_US_DEN < 0x10000 && T0_DIV_XMAX <= 0xFFFF && (T0_DIV_M * T0_US_DEN - (1UL << T0_DIV_K)) * T0_DIV_XMAX < (1UL << T0_DIV_K)
#define T0_DIV(x) ((uint16_t)((((uint32_t)(uint16_t)(x) * T0_DIV_M) >> 16)) >> (T0_DIV_K - 16))
#else
#define T0_DIV(x) ((x) / T0_US_DEN)
#endif
#if T0_SUB_MAX <= 0xFFFF
	uint16_t us = T0_DIV((uint16_t)f * (uint16_t)T0_FR_NUM + (uint16_t)t * (uint16_t)T0_US_NUM);
#else
	// Take the whole parts out first, so the division stays small.
#if T0_REM_MAX <= 0xFFFF
	typedef uint16_t t0_rem_t;
#elif T0_REM_MAX <= 0xFFFFFFFF
	typedef uint32_t t0_rem_t;
#else
	typedef uint64_t t0_rem_t;
#endif
	uint32_t us = f * (T0_FR_NUM / T0_US_DEN) + t * (T0_US_NUM / T0_US_DEN)
		+ T0_DIV((t0_rem_t)f * (T0_FR_NUM % T0_US_DEN) + (t0_rem_t)t * (T0_US_NUM % T0_US_DEN));
#endif
	return m * 1000 + us;
}
#endif

void delay(unsigned long ms)
{
	uint32_t start = micros();

	while (ms > 0) {
		yield();
		while ( ms > 0 && (micros() - start) >= 1000) {
			ms--;
			start += 1000;
		}
	}
}

void init()
{
	// this needs to be called before setup() or some functions won't
	// work there
	sei();
	
	// on the ATmega168, timer 0 is also used for fast hardware pwm
	// (using phase-correct PWM would mean that timer 0 overflowed half as often
	// resulting in different millis() behavior on the ATmega8 and ATmega168)
#if defined(TCCR0A) && defined(WGM01)
	sbi(TCCR0A, WGM01);
	sbi(TCCR0A, WGM00);
#endif  

	// set timer 0 prescale factor to 64
#if defined(__AVR_ATmega128__)
	// CPU specific: different values for the ATmega128
	sbi(TCCR0, CS02);
#elif defined(TCCR0) && defined(CS01) && defined(CS00)
	// this combination is for the standard atmega8
	sbi(TCCR0, CS01);
	sbi(TCCR0, CS00);
#elif defined(TCCR0B) && defined(CS01) && defined(CS00)
	// this combination is for the standard 168/328/1280/2560
	sbi(TCCR0B, CS01);
	sbi(TCCR0B, CS00);
#elif defined(TCCR0A) && defined(CS01) && defined(CS00)
	// this combination is for the __AVR_ATmega645__ series
	sbi(TCCR0A, CS01);
	sbi(TCCR0A, CS00);
#else
	#error Timer 0 prescale factor 64 not set correctly
#endif

	// enable timer 0 overflow interrupt
#if defined(TIMSK) && defined(TOIE0)
	sbi(TIMSK, TOIE0);
#elif defined(TIMSK0) && defined(TOIE0)
	sbi(TIMSK0, TOIE0);
#else
	#error	Timer 0 overflow interrupt not set correctly
#endif

	// timers 1 and 2 are used for phase-correct hardware pwm
	// this is better for motors as it ensures an even waveform
	// note, however, that fast pwm mode can achieve a frequency of up
	// 8 MHz (with a 16 MHz clock) at 50% duty cycle

#if defined(TCCR1B) && defined(CS11) && defined(CS10)
	TCCR1B = 0;

	// set timer 1 prescale factor to 64
	sbi(TCCR1B, CS11);
#if F_CPU >= 8000000L
	sbi(TCCR1B, CS10);
#endif
#elif defined(TCCR1) && defined(CS11) && defined(CS10)
	sbi(TCCR1, CS11);
#if F_CPU >= 8000000L
	sbi(TCCR1, CS10);
#endif
#endif
	// put timer 1 in 8-bit phase correct pwm mode
#if defined(TCCR1A) && defined(WGM10)
	sbi(TCCR1A, WGM10);
#endif

	// set timer 2 prescale factor to 64
#if defined(TCCR2) && defined(CS22)
	sbi(TCCR2, CS22);
#elif defined(TCCR2B) && defined(CS22)
	sbi(TCCR2B, CS22);
//#else
	// Timer 2 not finished (may not be present on this CPU)
#endif

	// configure timer 2 for phase correct pwm (8-bit)
#if defined(TCCR2) && defined(WGM20)
	sbi(TCCR2, WGM20);
#elif defined(TCCR2A) && defined(WGM20)
	sbi(TCCR2A, WGM20);
//#else
	// Timer 2 not finished (may not be present on this CPU)
#endif

#if defined(TCCR3B) && defined(CS31) && defined(WGM30)
	sbi(TCCR3B, CS31);		// set timer 3 prescale factor to 64
	sbi(TCCR3B, CS30);
	sbi(TCCR3A, WGM30);		// put timer 3 in 8-bit phase correct pwm mode
#endif

#if defined(TCCR4A) && defined(TCCR4B) && defined(TCCR4D) /* beginning of timer4 block for 32U4 and similar */
	sbi(TCCR4B, CS42);		// set timer4 prescale factor to 64
	sbi(TCCR4B, CS41);
	sbi(TCCR4B, CS40);
	sbi(TCCR4D, WGM40);		// put timer 4 in phase- and frequency-correct PWM mode	
	sbi(TCCR4A, PWM4A);		// enable PWM mode for comparator OCR4A
	sbi(TCCR4C, PWM4D);		// enable PWM mode for comparator OCR4D
#else /* beginning of timer4 block for ATMEGA1280 and ATMEGA2560 */
#if defined(TCCR4B) && defined(CS41) && defined(WGM40)
	sbi(TCCR4B, CS41);		// set timer 4 prescale factor to 64
	sbi(TCCR4B, CS40);
	sbi(TCCR4A, WGM40);		// put timer 4 in 8-bit phase correct pwm mode
#endif
#endif /* end timer4 block for ATMEGA1280/2560 and similar */	

#if defined(TCCR5B) && defined(CS51) && defined(WGM50)
	sbi(TCCR5B, CS51);		// set timer 5 prescale factor to 64
	sbi(TCCR5B, CS50);
	sbi(TCCR5A, WGM50);		// put timer 5 in 8-bit phase correct pwm mode
#endif

#if defined(ADCSRA)
	// set a2d prescaler so we are inside the desired 300-3000 kHz range.
	#if F_CPU >= 32000000 // 32 MHz / 16 = 2000 kHz : prescaler = 4
		sbi(ADCSRA, ADPS2);
		cbi(ADCSRA, ADPS1);
		cbi(ADCSRA, ADPS0);
	#elif F_CPU >= 16000000 // 16 MHz / 8 = 2000 kHz : prescaler = 3
		cbi(ADCSRA, ADPS2);
		sbi(ADCSRA, ADPS1);
		sbi(ADCSRA, ADPS0);
	#elif F_CPU >= 8000000 // 8 MHz / 4 = 2000 kHz : prescaler = 2
		cbi(ADCSRA, ADPS2);
		sbi(ADCSRA, ADPS1);
		cbi(ADCSRA, ADPS0);
	#else // Smallest prescaler is 1 (/2) : 4MHz=2000kHz, 2MHz=1000kHz, 1MHz=500kHz
		cbi(ADCSRA, ADPS2);
		cbi(ADCSRA, ADPS1);
		sbi(ADCSRA, ADPS0);
	#endif	
	// enable a2d conversions
	sbi(ADCSRA, ADEN);
#endif

	// the bootloader connects pins 0 and 1 to the USART; disconnect them
	// here so they can be used as normal digital i/o; they will be
	// reconnected in Serial.begin()
#if defined(UCSRB)
	UCSRB = 0;
#elif defined(UCSR0B)
	UCSR0B = 0;
#endif
}
