#include "Arduino.h"
#include "EEPROM.h"

#if defined( __LGT8FX8P__ )
void lgt_eeprom_init( uint8_t number_of_1KB_pages )
{
	// Never cover the serial bootloader (see lgt_e2prom_max_kb() in Arduino.h):
	// a bigger size than fits above it gets the biggest one that does.
	uint8_t kb = number_of_1KB_pages;
	if ( kb != 0 && kb != 2 && kb != 4 && kb != 8 ) kb = 1;	// as the switch below
	uint8_t max_kb = lgt_e2prom_max_kb();
	if ( kb > max_kb ) number_of_1KB_pages = max_kb;
	switch( number_of_1KB_pages )
	{
		case 0: // disable EEPROM emulation (0x0C: the reset value, as the core writes)
			LGT_TIMED_WRITE(ECCR, 0x0C);
		break;

		case 2: // 2KB EEPROM emulation (uses 4KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x4C | 0x01);
		break;

		case 4: // 4KB EEPROM emulation (uses 8KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x4C | 0x02);
		break;

		case 8: // 8KB EEPROM emulation (uses 16KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x4C | 0x03);
		break;
		
		default: // 1KB EEPROM emulation (uses 2KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x4C);
		break;
	}
}
#elif defined( __LGT_EEPROM_LIB_FOR_328D__ )
void lgt_eeprom_init( uint8_t number_of_1KB_pages )
{
	switch( number_of_1KB_pages )
	{
		case 0: // disable EEPROM emulation
			LGT_TIMED_WRITE(ECCR, 0x00);
		break;

		case 2: // 2KB EEPROM emulation (uses 4KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x40 | 0x01);
		break;

		case 4: // 4KB EEPROM emulation (uses 8KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x40 | 0x02);
		break;

		case 8: // 8KB EEPROM emulation (uses 16KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x40 | 0x03);
		break;
		
		default: // 1KB EEPROM emulation (uses 2KB of data in main Flash memory )
			LGT_TIMED_WRITE(ECCR, 0x40);
		break;
	}
}
#endif


int lgt_eeprom_size( bool theoretical )
{
#if defined( __LGT8FX8P__ ) || defined( __LGT_EEPROM_LIB_FOR_328D__ )

	if ( ECCR & 0x40 ) // EEPROM emulation enabled ?
	{
		return theoretical ?
			( 1024 << ( ECCR & 0x3 ) ) // thoerical size of the emulated EEPROM (see notes above)
			:
			( lgt_eeprom_free_space_per_1KB_page() << ( ECCR & 0x3 ) ) // actual number of bytes available to the user (see notes above)
			;
	}

	return 0;

#elif defined( __LGT8F88A__ )
	// The EEPROM is emulated using Flash too. 
	// Some bytes of the EEPROM are used to store fuse and flags.
	// Only 504 bytes are actually available for write.
	
	return theoretical ? 512 : 504; 

#else
	// other undetected boards ?
	
	(void)(theoretical); // suppress unused parameter warning
	
	#ifdef E2END
		return E2END+1;
	#else
		return 1024;
	#endif
#endif
}

#if defined(__LGT8FX8P__) || defined( __LGT_EEPROM_LIB_FOR_328D__ )
uint16_t lgt_eeprom_continuous_address_to_real_address( uint16_t address )
{
	// we recalculate the address so that we automatically skip 
	// every reserved last cell of every 1KB page (see notes above)

	if ( address >= lgt_eeprom_free_space_per_1KB_page() )
	{
		address = ( 1024 * ( address / lgt_eeprom_free_space_per_1KB_page() ) ) // selects the approriate 1KB page 
		        + ( address % lgt_eeprom_free_space_per_1KB_page() ) // selects the approriate byte on this 1KB page
		        ;
	}

	return address;
}

// The real address of a byte the sketch may use, or 0xFFFF if there is none:
// - continuous mode: address < lgt_eeprom_size(false), checked before the
//   translation (after it, the last 4 bytes of every 1 KB page beyond the
//   first were compared against the smaller usable size and refused);
// - real address mode: address < lgt_eeprom_size(true); for a write also not
//   one of the last 4 bytes of a 1 KB page, which hold the page flags.
static uint16_t lgt_eeprom_checked_address( uint16_t address, bool real_address_mode, bool write )
{
	if ( real_address_mode )
	{
		if ( address >= (uint16_t)lgt_eeprom_size( true ) ) return 0xFFFF;
		if ( write && ( address & 0x3FF ) >= lgt_eeprom_free_space_per_1KB_page() ) return 0xFFFF;
		return address;
	}
	if ( address >= (uint16_t)lgt_eeprom_size( false ) ) return 0xFFFF;
	return lgt_eeprom_continuous_address_to_real_address( address );
}
#endif

#if defined( __LGT8FX8P__ ) || defined( __LGT_EEPROM_LIB_FOR_328D__ )
uint8_t lgt_eeprom_read_byte( uint16_t address, bool real_address_mode )
{
	address = lgt_eeprom_checked_address( address, real_address_mode, false );
	if ( address == 0xFFFF ) return 0;

	EEARL = address & 0xff;
	EEARH = (address >> 8); 
	 
	EECR |= (1 << EERE);
	__asm__ __volatile__ ("nop" ::);
	__asm__ __volatile__ ("nop" ::);
	
	return EEDR;
}
#else
uint8_t lgt_eeprom_read_byte( uint16_t address )
{
	if ( address >= (uint16_t)lgt_eeprom_size( false ) ) return 0;
	
	EEARL = address & 0xff;
	EEARH = (address >> 8); 
	 
	EECR |= (1 << EERE);
	__asm__ __volatile__ ("nop" ::);
	__asm__ __volatile__ ("nop" ::);
	
	return EEDR;
}
#endif

#if defined( __LGT8FX8P__ ) || defined( __LGT_EEPROM_LIB_FOR_328D__ )
void lgt_eeprom_write_byte( uint16_t address, uint8_t value, bool real_address_mode )
{

	address = lgt_eeprom_checked_address( address, real_address_mode, true );
	if ( address == 0xFFFF ) return;
	
	uint8_t	__bk_sreg = SREG;

	// set address & data
	EEARL = address & 0xff;
	EEARH = (address >> 8);
	EEDR = value;
	 
	cli();
	EECR = 0x04;
	EECR = 0x02;
	SREG = __bk_sreg;
}
#else
void lgt_eeprom_write_byte( uint16_t address, uint8_t value )
{
	if ( address >= (uint16_t)lgt_eeprom_size( false ) ) return;
	
	uint8_t	__bk_sreg = SREG;

	// set address & data
	EEARL = address & 0xff;
	EEARH = (address >> 8);
	EEDR = value;
	 
	cli();
	EECR = 0x04;
	EECR = 0x02;
	SREG = __bk_sreg;
}
#endif

#if defined( __LGT8FX8P__ ) || defined( __LGT_EEPROM_LIB_FOR_328D__ )
void lgt_eeprom_read_block( uint8_t *pbuf, uint16_t address, uint16_t len, bool real_address_mode )
{
	uint16_t i;

	uint8_t *p = pbuf;

	for(i = 0; i < len; i++) {
		*p++ = lgt_eeprom_read_byte(address+i, real_address_mode );
	}
}
#else
void lgt_eeprom_read_block( uint8_t *pbuf, uint16_t address, uint16_t len )
{
	uint16_t i;

	uint8_t *p = pbuf;

	for(i = 0; i < len; i++) {
		*p++ = lgt_eeprom_read_byte(address+i);
	}
}
#endif

#if defined( __LGT8FX8P__ ) || defined( __LGT_EEPROM_LIB_FOR_328D__ )
void lgt_eeprom_write_block( uint8_t *pbuf, uint16_t address, uint16_t len, bool real_address_mode )
{
	uint16_t i;

	uint8_t *p = pbuf;

	for(i = 0; i < len; i++) {
		lgt_eeprom_write_byte( address+i, *p++, real_address_mode );
	}
}
#else
void lgt_eeprom_write_block( uint8_t *pbuf, uint16_t address, uint16_t len )
{
	uint16_t i;

	uint8_t *p = pbuf;

	for(i = 0; i < len; i++) {
		lgt_eeprom_write_byte( address+i, *p++ );
	}
}
#endif

#if defined(__LGT8FX8P__) 
	// The 32-bit accesses use real addresses. The chip reads and writes the
	// whole word at address & ~3, so check that word: it must be inside the
	// E2PROM, and a write must not touch the last 4 bytes of a 1 KB page,
	// which hold the page flags (as for lgt_eeprom_write_byte).
	static bool lgt_eeprom_word_ok( uint16_t address, bool write )
	{
		address &= ~3;
		return lgt_eeprom_checked_address( address, true, write ) != 0xFFFF
		    && lgt_eeprom_checked_address( address + 3, true, write ) != 0xFFFF;
	}

	uint32_t lgt_eeprom_read32( uint16_t address )
	{
		uint32_t dwTmp;

		if ( !lgt_eeprom_word_ok( address, false ) ) return 0;

		 EEARL = address & 0xff;
		 EEARH = (address >> 8);
		 
		 EECR |= (1 << EERE);
		
		 __asm__ __volatile__ ("nop" ::);
		 __asm__ __volatile__ ("nop" ::);
		
		dwTmp = E2PD0;
		dwTmp |= ((uint32_t)E2PD1 << 8);
		dwTmp |= ((uint32_t)E2PD2 << 16);
		dwTmp |= ((uint32_t)E2PD3 << 24);

		// return data from data register
		return dwTmp;	
	}

	void lgt_eeprom_write32( uint16_t address, uint32_t value )
	{
		if ( !lgt_eeprom_word_ok( address, true ) ) return;

		uint8_t __bk_sreg = SREG;

		EEARL = 0;
		EEDR = value;
		EEARL = 1;
		EEDR = value >> 8;
		EEARL = 2;
		EEDR = value >> 16;
		EEARL = 3;
		EEDR = value >> 24;

		EEARH = address >> 8;
		EEARL = address & 0xff;

		// Program Mode
		cli();
		EECR = 0x44;
		EECR = 0x42;
		
		SREG = __bk_sreg;	
	}

	// ----------------------------------------------------------------------
	// public: write bundle of data to E2PROM with SWM mode enable
	// ----------------------------------------------------------------------
	void lgt_eeprom_writeSWM( uint16_t address, uint32_t *pData, uint16_t length )
	{
		uint16_t i;
		uint8_t __bk_sreg;

		// length 0 would leave SWM on (it is turned off before the last word)
		if ( length == 0 ) return;
		for ( i = 0; i < length; i++ )
			if ( !lgt_eeprom_word_ok( address + 4 * i, true ) ) return;

		lgt_eeprom_reset();
		lgt_eeprom_SWM_ON();

		EEARH = address >> 8;
		EEARL = address;

		for( i = 0; i < length; i++ ) 
		{
			E2PD0 = (uint8_t) pData[i];
			E2PD1 = (uint8_t)(pData[i] >> 8);
			E2PD2 = (uint8_t)(pData[i] >> 16);
			E2PD3 = (uint8_t)(pData[i] >> 24);

			if( i == (length - 1) )  // the last word
			{
				lgt_eeprom_SWM_OFF();
			}

			__bk_sreg = SREG;
			cli();

			EECR = 0x44;
			EECR = 0x42;
			SREG = __bk_sreg;	
		}
	}

	// ----------------------------------------------------------------------
	// public: read bundle of data to E2PROM with SWM mode enable
	// ----------------------------------------------------------------------
	void lgt_eeprom_readSWM( uint16_t address, uint32_t *pData, uint16_t length )
	{
		uint16_t i;

		// length 0 would leave SWM on (it is turned off before the last word)
		if ( length == 0 ) return;
		for ( i = 0; i < length; i++ )
			if ( !lgt_eeprom_word_ok( address + 4 * i, false ) ) return;

		lgt_eeprom_reset();
		lgt_eeprom_SWM_ON();

		EEARH = address >> 8;
		EEARL = address;

		for(i = 0; i < length; i++) 
		{
			if(i == (length - 1)) // the last word
			{
				lgt_eeprom_SWM_OFF();
			}

			EECR |= (1 << EERE);
			
			__asm__ __volatile__ ("nop" ::);
			__asm__ __volatile__ ("nop" ::);

			pData[i]  =  (uint32_t)E2PD0;
			pData[i] |= ((uint32_t)E2PD1 << 8);
			pData[i] |= ((uint32_t)E2PD2 << 16);
			pData[i] |= ((uint32_t)E2PD3 << 24);
		}
	}
#else
	uint32_t lgt_eeprom_read32( uint16_t address )
	{ 
		// Emulation :
		uint32_t data;
		lgt_eeprom_read_block( (uint8_t*)&data, address, sizeof( data ) );
		return data; 
	}
	void     lgt_eeprom_write32( uint16_t address, uint32_t data ) 
	{ 
		// Emulation :
		lgt_eeprom_write_block( (uint8_t*)&data, address, sizeof(data) );
	}

	void lgt_eeprom_writeSWM( uint16_t address, uint32_t *pdata, uint16_t len) 
	{ 
		// Emulation :
		lgt_eeprom_write_block( (uint8_t*)pdata, address, len*sizeof(uint32_t) );
	}
	void  lgt_eeprom_readSWM( uint16_t address, uint32_t *pdata, uint16_t len) 
	{ 
		// Emulation :
		lgt_eeprom_read_block( (uint8_t*)pdata, address, len*sizeof(uint32_t) );
	}
#endif



