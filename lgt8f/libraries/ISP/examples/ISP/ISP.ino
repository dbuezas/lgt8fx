// ISP of the lgt8fx core (https://github.com/dbuezas/lgt8fx/), based on
// brother_yan's LGTISP and LarduinoISP. Called LarduinoISP here until December 2026.
//
// 20 July 2020 David Buezas
// - Bundled
// * Upload it like any other sketch (default menus).
// * Before using the ISP to program another board, 
//   connect (in the ISP board) the reset pin to gnd via a capacitor,
//   or (at your own risk) short reset to vcc.
// https://github.com/dbuezas/lgt8fx/
//
// December 2026 David Buezas
// - Ported from brother_yan's LGTISP v6.2-v6.4: GUID read (command 'z') and
//   the unlock that erases only the first 1 KB of flash.
// - Ported from SuperUserNameMan's fork: avrdude terminal mode (-t) commands
//   "dump flash", "dump eeprom", "dump lock" (0x3e locked, 0x3f unlocked),
//   and "write lock 0 0" (unlock a locked chip by erasing only its first 1 KB).
// - E2PROM writes are refused (they never worked): avrdude 8 answers a write
//   that does not read back with a chip erase.
// - Entering programming mode no longer erases a locked chip. The whole chip
//   is erased by avrdude's chip erase (-e, or its automatic erase before
//   writing flash) or else before the first flash page is written, as before.
//
// author : brother_yan (https://github.com/brother-yan/LGTISP)
// avrdude terminal support : SuperUserNameMan (https://github.com/SuperUserNameMan/LGTISP)
//
// LarduinoISP for LGT8FX8P series
// Project fork from
//    - ArduinoISP version 04m3
// Copyright (c) 2008-2011 Randall Bohn
// If you require a license, see 
//     http://www.opensource.org/licenses/bsd-license.php
//
// This sketch turns the Arduino into a AVRISP
// using the following arduino pins:
//
// pin name:    Arduino:          LGT8FX8P:
// slave reset: 10:               PC6/RESET 
// SWD:         12:               PE2/SWD
// SWC:         13:               PE0/SCK
// Make sure to 
// Put an LED (with resistor) on the following pins:
// 9: Heartbeat   - shows the programmer is running
// 8: Error       - Lights up if something goes wrong (use red if that makes sense)
// 7: Programming - In communication with the slave
//
// 23 July 2011 Randall Bohn
// -Address Arduino issue 509 :: Portability of ArduinoISP
// http://code.google.com/p/arduino/issues/detail?id=509
//
// October 2010 by Randall Bohn
// - Write to EEPROM > 256 bytes
// - Better use of LEDs:
// -- Flash LED_PMODE on each flash commit
// -- Flash LED_PMODE while writing EEPROM (both give visual feedback of writing progress)
// - Light LED_ERR whenever we hit a STK_NOSYNC. Turn it off when back in sync.
// - Use pins_arduino.h (should also work on Arduino Mega)
//
// October 2009 by David A. Mellis
// - Added support for the read signature command
// 
// February 2009 by Randall Bohn
// - Added support for writing to EEPROM (what took so long?)
// Windows users should consider WinAVR's avrdude instead of the
// avrdude included with Arduino software.
//
// January 2008 by Randall Bohn
// - Thanks to Amplificar for helping me with the STK500 protocol
// - The AVRISP/STK500 (mk I) protocol is used in the arduino bootloader
// - The SPI functions herein were developed for the AVR910_ARD programmer 
// - More information at http://code.google.com/p/mega-isp

// ISP for the LGT8FX8P series
#include "swd_lgt8fx8p.h"

// The serial port (USART0, 115200 baud, D0/D1) is driven here, not through
// `Serial`. If avrdude did not erase the chip before (avrdude -D), the first
// STK_PROG_PAGE erases it (about 240 ms of delays) after reading only its
// first 4 bytes. avrdude has already sent the rest of the packet by then (a
// 128-byte page and CRC_EOP for an atmega328p), so the core's 64-byte RX
// buffer dropped half the page. This ring buffer holds 255 bytes, and the
// core's HardwareSerial (and its USART ISRs) is not linked in, so the default
// buffer size of normal sketches does not matter. Do not use `Serial` in this
// sketch: its ISR would clash with this one at link time.
#define BAUDRATE 115200

static volatile uint8_t rx_buf[256]; // indexed by uint8_t: wraps by itself
static volatile uint8_t rx_head;     // written only by the ISR
static volatile uint8_t rx_tail;     // written only by getch()

ISR(USART_RX_vect)
{
  uint8_t status = UCSR0A;
  uint8_t c = UDR0;
  if (status & _BV(UPE0)) return; // parity error: drop it, like HardwareSerial
  uint8_t next = rx_head + 1;
  if (next != rx_tail) { // full: drop the byte, like HardwareSerial
    rx_buf[rx_head] = c;
    rx_head = next;
  }
}

static void uart_begin()
{
  // Same settings as Serial.begin(BAUDRATE): U2X, 8N1.
  uint16_t ubrr = (F_CPU / 4 / BAUDRATE - 1) / 2;
  UCSR0A = _BV(U2X0);
  UBRR0H = ubrr >> 8;
  UBRR0L = ubrr;
  UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
  UCSR0B = _BV(RXEN0) | _BV(TXEN0) | _BV(RXCIE0);
}

static bool uart_available()
{
  return rx_head != rx_tail;
}

static void uart_putc(uint8_t c)
{
  while (!(UCSR0A & _BV(UDRE0)));
  UDR0 = c;
}

static void uart_puts(const char *s)
{
  while (*s) uart_putc(*s++);
}

#define RESET	10
#define LED_HB    9
#define LED_ERR   8
#define LED_PMODE 7
#define PROG_FLICKER true

#define HWVER 3
#define SWMAJ 5
#define SWMIN 1

// STK Definitions
#define STK_OK      0x10
#define STK_FAILED  0x11
#define STK_UNKNOWN 0x12
#define STK_INSYNC  0x14
#define STK_NOSYNC  0x15
#define CRC_EOP     0x20 //ok it is a space...

void pulse(int pin, int times);

void setup() 
{
  SWD_init();
  uart_begin();

  // pulse() and prog_lamp() drive these pins; without pinMode a
  // digitalWrite() only toggled the input pull-up.
  pinMode(LED_PMODE, OUTPUT);
  pinMode(LED_ERR, OUTPUT);
  pinMode(LED_HB, OUTPUT);

  //pulse(LED_PMODE, 2);
  //pulse(LED_ERR, 2);
  //pulse(LED_HB, 2);
}

uint8_t error=0;
uint8_t pmode=0;
uint8_t chip_erased; // set once the whole chip was erased in this session

// address for reading and writing, set by 'U' command
int address;
uint8_t buff[256]; // global block storage

#define beget16(addr) (*addr * 256 + *(addr+1) )
typedef struct param {
  uint8_t devicecode;
  uint8_t revision;
  uint8_t progtype;
  uint8_t parmode;
  uint8_t polling;
  uint8_t selftimed;
  uint8_t lockbytes;
  uint8_t fusebytes;
  uint8_t flashpoll;
  uint16_t eeprompoll;
  uint16_t pagesize;
  uint16_t eepromsize;
  uint32_t flashsize;
}  parameter_t;
parameter_t param;

// this provides a heartbeat on pin 9, so you can tell the software is running.
uint8_t hbval=128;
uint8_t hbdelta=8;
void heartbeat() 
{
  if (hbval > 192) hbdelta = -hbdelta;
  if (hbval < 32) hbdelta = -hbdelta;
  hbval += hbdelta;
  analogWrite(LED_HB, hbval);
  delay(40);
}

void loop(void) 
{
  // is pmode active?
/*
  if (pmode) digitalWrite(LED_PMODE, HIGH); 
  else digitalWrite(LED_PMODE, LOW);
  // is taddress an error?
  if (error) digitalWrite(LED_ERR, HIGH); 
  else digitalWrite(LED_ERR, LOW);
*/
  // light the heartbeat LED
  //heartbeat();
  if (uart_available())
    avrisp();
}

uint8_t getch() {
  while (!uart_available());
  uint8_t c = rx_buf[rx_tail];
  rx_tail = rx_tail + 1;
  return c;
}

void fill(int n) 
{
  for (int x = 0; x < n; x++) {
    buff[x] = getch();
  }
}

#define PTIME 30
void pulse(int pin, int times) 
{
  do {
    digitalWrite(pin, HIGH);
    delay(PTIME);
    digitalWrite(pin, LOW);
    delay(PTIME);
  } 
  while (times--);
}

void prog_lamp(int state) 
{
  if (PROG_FLICKER)
    digitalWrite(LED_PMODE, state);
}

void empty_reply() 
{
  if (CRC_EOP == getch()) {
    uart_putc(STK_INSYNC);
    uart_putc(STK_OK);
  } 
  else {
    error++;
    uart_putc(STK_NOSYNC);
  }
}

void breply(uint8_t b) 
{
  if (CRC_EOP == getch()) {
    uart_putc(STK_INSYNC);
    uart_putc(b);
    uart_putc(STK_OK);
  } 
  else {
    error++;
    uart_putc(STK_NOSYNC);
  }
}

void get_version(uint8_t c) 
{
  switch(c) {
  case 0x80:
    breply(HWVER);
    break;
  case 0x81:
    breply(SWMAJ);
    break;
  case 0x82:
    breply(SWMIN);
    break;
  case 0x93:
    breply('S'); // serial programmer
    break;
  default:
    breply(0);
  }
}

void set_parameters() 
{
  // call this after reading paramter packet into buff[]
  param.devicecode = buff[0];
  param.revision   = buff[1];
  param.progtype   = buff[2];
  param.parmode    = buff[3];
  param.polling    = buff[4];
  param.selftimed  = buff[5];
  param.lockbytes  = buff[6];
  param.fusebytes  = buff[7];
  param.flashpoll  = buff[8]; 
  // ignore buff[9] (= buff[8])
  // following are 16 bits (big endian)
  param.eeprompoll = beget16(&buff[10]);
  param.pagesize   = beget16(&buff[12]);
  param.eepromsize = beget16(&buff[14]);

  // 32 bits flashsize (big endian)
  param.flashsize = buff[16] * 0x01000000
    + buff[17] * 0x00010000
    + buff[18] * 0x00000100
    + buff[19];

}

void start_pmode(uint8_t chip_erase) 
{
  digitalWrite(RESET, HIGH);
  pinMode(RESET, OUTPUT);
  delay(20);
  digitalWrite(RESET, LOW);
  
  SWD_init();
  SWD_Idle(10);
  
  pmode = SWD_UnLock(chip_erase);
  if (!pmode)
    pmode = SWD_UnLock(chip_erase);
}

void end_pmode()
{
  SWD_exit();
  pmode = 0;
  chip_erased = 0;
  
  digitalWrite(RESET, HIGH);
  pinMode(RESET, INPUT);
}

// Sends length bytes from byte address addr of the target's flash, or of
// its E2PROM if eeprom is set, to the serial port.
void send_bytes(uint16_t addr, uint16_t length, bool eeprom)
{
  SWD_EEE_CSEQ(0x00, 0x01);
  uint16_t base = eeprom ? eeprom_base() : 0;
  uint32_t data = 0;
  for (uint16_t i = 0; i < length; ++i, ++addr)
    {
      // The lgt8fx8p reads its flash in 4-byte words.
      uint16_t a = eeprom ? base + (addr & 0x3ff) : addr;
      if (i == 0 || a % 4 == 0)
        data = SWD_EEE_Read(a / 4);
      uart_putc(((uint8_t *)&data)[a % 4]);
    }
  SWD_EEE_CSEQ(0x00, 0x01);
}

// Flash byte address of the newest copy of the E2PROM.
// (SuperUserNameMan, https://github.com/SuperUserNameMan/LGTISP/issues/5)
// The E2PROM is emulated at the end of the flash: each 1 KB page uses two
// 1 KB flash pages. On every update the controller writes the new data to
// the older copy and marks it newer. The last 2 bytes of each copy are its
// flag and 0x55, so only 1022 bytes of each page hold data.
// avrdude only knows the 1 KB E2PROM of an atmega328p, so this is the last
// 1 KB page (of a larger E2PROM too: "dump flash" shows the others).
// Must be called between SWD_EEE_CSEQ(0x00, 0x01) calls.
uint16_t eeprom_base()
{
  uint16_t base = 0x8000 - 2048;
  uint32_t w0 = SWD_EEE_Read((base + 1024 - 4) / 4);
  uint32_t w1 = SWD_EEE_Read((base + 2048 - 4) / 4);
  // A copy without 0x55 at its end counts as flag 0xf.
  uint8_t f0 = ((uint8_t *)&w0)[3] == 0x55 ? ((uint8_t *)&w0)[2] & 0xf : 0xf;
  uint8_t f1 = ((uint8_t *)&w1)[3] == 0x55 ? ((uint8_t *)&w1)[2] & 0xf : 0xf;
  switch ((f0 << 4) | f1) {
  case 0xf0: // the first copy is blank
  case 0xf1: case 0xf2: case 0xf3: // should not happen (power loss?)
  case 0x30: // 0 is newer than 3
  case 0x23: // 3 is newer than 2
  case 0x12: // 2 is newer than 1
  case 0x01: // 1 is newer than 0
  case 0x13: case 0x02: // should not happen
    return base + 1024;
  default: // equal flags and anything else: the first copy
    return base;
  }
}

// Replies to a universal command with one byte of flash or E2PROM.
void reply_byte(uint16_t addr, bool eeprom)
{
  if (CRC_EOP == getch()) {
    uart_putc(STK_INSYNC);
    send_bytes(addr, 1, eeprom);
    uart_putc(STK_OK);
  }
  else {
    error++;
    uart_putc(STK_NOSYNC);
  }
}

// Universal commands are the SPI commands of an AVR (see the "Serial
// Programming Instruction Set" of the atmega328p datasheet), which avrdude
// sends for single bytes, e.g. in terminal mode.
void universal() 
{
  fill(4);

  if(buff[0] == 0x30 && buff[1] == 0x00) {
    switch(buff[2]) {
    case 0x00:
      breply(0x1e);
      break;
    case 0x01:
      breply(0x95);
      break;
    case 0x02:
      breply(0x0f);
      break;
    default:
      breply(0xff);
      break;  
    }
  } else if(buff[0] == 0xf0) {
    breply(0x00);
  } else if(buff[0] == 0x20 || buff[0] == 0x28) { // read flash, low/high byte
    reply_byte((((buff[1] << 8) | buff[2]) << 1) | (buff[0] == 0x28), false);
  } else if(buff[0] == 0xa0) { // read E2PROM
    reply_byte((buff[1] << 8) | buff[2], true);
  } else if((buff[0] & 0xfc) == 0xc0) { // write E2PROM (byte, page load, page)
    // Not supported: fail, see write_eeprom().
    if (CRC_EOP == getch()) {
      uart_putc(STK_INSYNC);
      uart_putc(0x00);
      uart_putc(STK_FAILED);
    } else {
      error++;
      uart_putc(STK_NOSYNC);
    }
  } else if(buff[0] == 0x58 && buff[1] == 0x00) { // read lock bits
    char swdid[4] = { 0x3f }; // unlocked if it was erased in this session
    if (!chip_erased)
      SWD_ReadSWDID(swdid);
    breply(swdid[0]);
  } else if(buff[0] == 0xac && buff[1] == 0xe0) { // write lock bits
    // "write lock 0 0": unlock a locked chip, erasing only its first 1 KB.
    // Other values (avrdude -Ulock:w:0x3f:m) do nothing.
    if ((buff[3] & 0x3f) == 0) {
      end_pmode();
      start_pmode(SWD_CRACK);
    }
    breply(0xff);
  } else if(buff[0] == 0xac && buff[1] == 0x80) { // chip erase (avrdude -e)
    end_pmode();
    start_pmode(SWD_CHIP_ERASE);
    chip_erased = pmode;
    breply(0xff);
  } else {
    breply(0xff);
  }
}

void write_flash(int length) 
{
  fill(length);
  if (CRC_EOP == getch()) {
    uart_putc(STK_INSYNC);
    uart_putc(write_flash_pages(length));
  } 
  else {
    error++;
    uart_putc(STK_NOSYNC);
  }
}

uint8_t write_flash_pages(int length)
{
  int addr = address / 2;
  /*
  The lgt8fx8p addresses its flash in 4-byte words, an AVR in 2-byte words;
  avrdude sends 2-byte word addresses (see case 'U' in avrisp()).
  */
  
  SWD_EEE_CSEQ(0x00, addr);
  SWD_EEE_CSEQ(0x84, addr);
  SWD_EEE_CSEQ(0x86, addr);
  
  for (int i = 0; i < length; i += 4)
    {
      SWD_EEE_Write(*((uint32_t *)(&buff[i])), addr);
      ++addr;
    }
  
  SWD_EEE_CSEQ(0x82, addr - 1);
  SWD_EEE_CSEQ(0x80, addr - 1);
  SWD_EEE_CSEQ(0x00, addr - 1);
  
  return STK_OK;
}

// Writing the E2PROM is not supported: the page is refused with STK_FAILED.
// Accepting it without writing is not safe: avrdude 8 reads the page back,
// and when it does not match, it erases the whole chip and writes it again.
uint8_t write_eeprom(int length) 
{
  fill(length);
  error++;
  return STK_FAILED;
}

void program_page() 
{
  char result = (char) STK_FAILED;

  // get length
  uint16_t length = getch() << 8;
  length += getch();

  char memtype = getch();
  if (length > sizeof(buff)) {
    // Would overflow buff[]: refuse it, as ArduinoISP does. avrdude stops.
    error++;
    uart_putc(STK_FAILED);
    return;
  }
  // flash memory @address, (length) bytes
  if (memtype == 'F') {
    if (!chip_erased)
      {
        // Erase (and unlock) the whole chip before the first page.
        error = 0;
        end_pmode();
        start_pmode(SWD_CHIP_ERASE);
        chip_erased = 1;
      }
    write_flash(length);
    return;
  }
  if (memtype == 'E') {
    result = (char)write_eeprom(length);
    if (CRC_EOP == getch()) {
      uart_putc(STK_INSYNC);
      uart_putc(result);
    } 
    else {
      error++;
      uart_putc(STK_NOSYNC);
    }
    return;
  }
  uart_putc(STK_FAILED);
  return;
}

char flash_read_page(int length)
{
  // address is a word address, get the byte address
  send_bytes(address * 2, length, false);
  return STK_OK;
}

char eeprom_read_page(uint16_t length) 
{
  // avrdude sends E2PROM byte addresses to an stk500v1 programmer
  send_bytes(address, length, true);
  return STK_OK;
}

void read_page() 
{
  char result = (char)STK_FAILED;

  uint16_t length = getch() << 8;
  length += getch();
  char memtype = getch();
  if (CRC_EOP != getch()) {
    error++;
    uart_putc(STK_NOSYNC);
    return;
  }
  uart_putc(STK_INSYNC);

  if (memtype == 'F') result = flash_read_page(length);
  if (memtype == 'E') result = eeprom_read_page(length);
  uart_putc(result);
  return;
}

void read_signature() 
{
  if (CRC_EOP != getch()) {
    error++;
    uart_putc(STK_NOSYNC);
    return;
  }
  
  // Same bytes as the 'V' (universal) reply above: 1E 95 0F, the ATmega328P
  // signature that avrdude checks for -patmega328p (and for -plgt8f328p).
  // avrdude's stk500v1 reads it with 'V'; 'u' is used by -carduino.
  uart_putc(STK_INSYNC);
  uart_putc(0x1e);
  uart_putc(0x95);
  uart_putc(0x0f);
  uart_putc(STK_OK);
}

//////////////////////////////////////////
//////////////////////////////////////////


////////////////////////////////////
////////////////////////////////////
void avrisp()
{ 
  uint8_t data, low, high;
  uint8_t ch = getch();
  switch (ch) {
  case '0': // signon
    error = 0;
    empty_reply();
    break;
  case '1':
    if (getch() == CRC_EOP) {
      uart_putc(STK_INSYNC);
      uart_puts("AVR ISP");
      uart_putc(STK_OK);
    } else {
      error++;
      uart_putc(STK_NOSYNC);
    }
    break;
  case 'z': // 0x7a, not in the STK500 protocol: read the target's GUID (brother_yan)
    if (getch() == CRC_EOP) {
      uint8_t was_pmode = pmode;
      if (!pmode)
        start_pmode(SWD_CONNECT); // erases nothing
      char guid[4];
      SWD_ReadGUID(guid);
      uart_putc(STK_INSYNC);
      if (pmode) {
        for (uint8_t i = 0; i < 4; i++)
          uart_putc(guid[i]);
        uart_putc(STK_OK);
      } else {
        uart_putc(STK_FAILED);
      }
      if (!was_pmode)
        end_pmode();
    } else {
      error++;
      uart_putc(STK_NOSYNC);
    }
    break;
  case 'A':
    get_version(getch());
    break;
  case 'B':	// optional for lgt8fx8d series
    fill(20);
    set_parameters();
    empty_reply();
    break;
  case 'E': // extended parameters - ignore for now
    fill(5);
    empty_reply();
    break;

  case 'P':
    if (pmode) {
      pulse(LED_ERR, 3);
    } else {
      start_pmode(SWD_CONNECT);
      chip_erased = 0;
    }
    if (pmode)
      empty_reply();
    else
      {
        if (CRC_EOP == getch()) {
          uart_putc(STK_INSYNC);
          uart_putc(STK_FAILED);
        } 
        else {
          error++;
          uart_putc(STK_NOSYNC);
        }
      }
    break;
  case 'U': // set address (word)
    address = getch();
    address += (getch() << 8);
    empty_reply();
    break;
  case 0x60: //STK_PROG_FLASH
    low = getch();
    high = getch();
    empty_reply();
    break;
  case 0x61: //STK_PROG_DATA
    data = getch();
    empty_reply();
    break;
  case 0x64: //STK_PROG_PAGE
    program_page();
    break;
  case 0x74: //STK_READ_PAGE 't'
    read_page();    
    break;
  case 'V': //0x56
    universal();
    break;
  case 'Q': //0x51
    error=0;
    end_pmode();
    empty_reply();
    break;
  case 0x75: //STK_READ_SIGN 'u'
    read_signature();
    break;
    // expecting a command, not CRC_EOP
    // this is how we can get back in sync
  case CRC_EOP:
    error++;
    uart_putc(STK_NOSYNC);
    break;

    // anything else we will return STK_UNKNOWN
  default:
    error++;
    if (CRC_EOP == getch()) 
      uart_putc(STK_UNKNOWN);
    else
      uart_putc(STK_NOSYNC);
  }
}