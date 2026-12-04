/*
  eeprom_lgt8fx.c - avr-libc's <avr/eeprom.h> functions for the LGT8F328P

  The LGT8F328P has no real EEPROM. It emulates one in program flash (the
  E2PCTL controller, configured by ECCR). avr-libc's eeprom_*() functions do
  not work on it: they start a write with "sbi EECR, EEMPE; sbi EECR, EEPE"
  (EECR = 0x06), but the LGT needs EECR = 0x04 and then EECR = 0x02. Reads
  also return wrong data. The core turns the emulation on at start-up
  (main.cpp), and these functions replace avr-libc's, so sketches and
  libraries that use <avr/eeprom.h> work.

  Addresses are the emulated E2PROM's real addresses. The datasheet keeps
  the last 2 bytes of each 1 KB for the page state; since the emulation
  works in 32-bit words, the whole last word (bytes 1020-1023) is left
  alone: writes there are ignored and reads give 0xFF, so a loop up to E2END
  (1023) cannot damage it. Addresses past the size set in ECCR (the "E2PROM size"
  menu, E2PROM_KB; see also EEPROM.h's change_size()) are treated the same way.
  With more than 1 KB, EEPROM.h's read()/write() use "continuous" addresses
  that skip those 4 bytes, so its address N is not the same byte as
  eeprom_read_byte(N) past 1019.

  Each byte write rewrites a flash page: the CPU stops for that time, with
  interrupts off. Prefer eeprom_update_*(), which skips unchanged bytes.

  The E2PROM library (EEPROM.h) has its own functions and does not use these.

  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.
*/

#include "Arduino.h"	// defines __LGT8FX8P__ (through pins_arduino.h)
#include <avr/eeprom.h>

#if defined(__LGT8FX8P__)

#define LGT_EE_PAGE_DATA 1020	// usable bytes in each 1 KB of emulated E2PROM

static uint8_t lgt_ee_valid(uint16_t addr)
{
	uint8_t eccr = ECCR;
	if (!(eccr & 0x40)) return 0;			// EEN: emulation off
	if (addr >= (1024u << (eccr & 0x03))) return 0;	// ECS: 1/2/4/8 KB
	return (addr & 0x3ff) < LGT_EE_PAGE_DATA;
}

static void lgt_ee_wait(void)
{
	while (EECR & (1 << EEPE));
}

uint8_t eeprom_read_byte(const uint8_t *p)
{
	uint16_t addr = (uint16_t)p;
	if (!lgt_ee_valid(addr)) return 0xff;
	lgt_ee_wait();
	EEARL = addr & 0xff;
	EEARH = addr >> 8;
	EECR = (1 << EERE);	// also sets 8-bit mode (EEPM = 0): EEPROM.h may leave 32-bit mode on
	__asm__ __volatile__ ("nop\n\tnop" ::);
	return EEDR;
}

static void lgt_ee_write(uint16_t addr, uint8_t value)
{
	if (!lgt_ee_valid(addr)) return;
	lgt_ee_wait();
	EEARL = addr & 0xff;
	EEARH = addr >> 8;
	EEDR = value;
	uint8_t sreg = SREG;
	__asm__ __volatile__ ("cli" ::: "memory");
	EECR = (1 << EEMPE);	// 0x04, then EEPE alone: the LGT's write sequence
	EECR = (1 << EEPE);	// 0x02
	SREG = sreg;
	lgt_ee_wait();
}

void eeprom_write_byte(uint8_t *p, uint8_t value)
{
	lgt_ee_write((uint16_t)p, value);
}

void eeprom_update_byte(uint8_t *p, uint8_t value)
{
	if (eeprom_read_byte(p) != value)
		lgt_ee_write((uint16_t)p, value);
}

void eeprom_read_block(void *dst, const void *src, size_t n)
{
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;
	while (n--) *d++ = eeprom_read_byte(s++);
}

void eeprom_write_block(const void *src, void *dst, size_t n)
{
	const uint8_t *s = (const uint8_t *)src;
	uint8_t *d = (uint8_t *)dst;
	while (n--) eeprom_write_byte(d++, *s++);
}

void eeprom_update_block(const void *src, void *dst, size_t n)
{
	const uint8_t *s = (const uint8_t *)src;
	uint8_t *d = (uint8_t *)dst;
	while (n--) eeprom_update_byte(d++, *s++);
}

uint16_t eeprom_read_word(const uint16_t *p)
{
	uint16_t v;
	eeprom_read_block(&v, p, sizeof(v));
	return v;
}

uint32_t eeprom_read_dword(const uint32_t *p)
{
	uint32_t v;
	eeprom_read_block(&v, p, sizeof(v));
	return v;
}

float eeprom_read_float(const float *p)
{
	float v;
	eeprom_read_block(&v, p, sizeof(v));
	return v;
}

void eeprom_write_word(uint16_t *p, uint16_t value)   { eeprom_write_block(&value, p, sizeof(value)); }
void eeprom_write_dword(uint32_t *p, uint32_t value)  { eeprom_write_block(&value, p, sizeof(value)); }
void eeprom_write_float(float *p, float value)        { eeprom_write_block(&value, p, sizeof(value)); }
void eeprom_update_word(uint16_t *p, uint16_t value)  { eeprom_update_block(&value, p, sizeof(value)); }
void eeprom_update_dword(uint32_t *p, uint32_t value) { eeprom_update_block(&value, p, sizeof(value)); }
void eeprom_update_float(float *p, float value)       { eeprom_update_block(&value, p, sizeof(value)); }

#endif
