#include "swd_lgt8fx8p.h"

void SWD_init()
{
  // set to output
  SWDIF_DIR |= (SWDIF_CLK | SWDIF_DAT);
  // clear output
  SWD_CLR();
  SWC_CLR();
}

void SWD_exit()
{
  /* do not halt the CPU after reset, and lock the flash */
  SWD_WriteByte(1, 0xb1, 0);
  SWD_WriteByte(0, 0x0d, 1);
  SWD_Idle(2);
  
  delayus(200);
  
  /* software reset */
  SWD_WriteByte(1, 0xb1, 0);
  SWD_WriteByte(0, 0x0c, 1);
  SWD_Idle(2);
  
  SWD_Idle(40);
  
  SWDIF_DIR &= ~(SWDIF_CLK | SWDIF_DAT);
}

void SWD_WriteByte(uint8_t start, uint8_t data, uint8_t stop)
{
  volatile uint8_t cnt;
  
  if(start) {
    SWC_CLR();
    SWD_Delay();
    SWD_CLR();
    SWD_Delay();
    SWC_SET();
    SWD_Delay();
  }
  
  // send data
  for(cnt = 0; cnt < 8; cnt++)
  {
    SWC_CLR();
    if(data & 0x1) SWD_SET();
    else SWD_CLR();
    SWD_Delay();
    data >>= 1;
    SWC_SET();
    SWD_Delay();
  }
  
  SWC_CLR();
  if(stop) SWD_SET();
  else SWD_CLR();
  
  SWD_Delay();
  SWC_SET();
  SWD_Delay();
}

uint8_t SWD_ReadByte(uint8_t start, uint8_t stop)
{
  volatile uint8_t cnt;
  volatile uint8_t bRes = 0;
  
  if(start)
  {
    SWC_CLR();
    SWD_Delay();
    SWD_CLR();
    SWD_Delay();
    SWC_SET();
    SWD_Delay();		
  }
  
  SWD_IND();
  //SWD_Delay();
  for(cnt = 0; cnt < 8; cnt++)
  {
    bRes >>= 1;
    SWC_CLR();
    SWD_Delay();
    if(SWDIF_PIN & SWDIF_DAT)
      bRes |= 0x80;
    
    SWC_SET();
    SWD_Delay();
  }
  
  SWD_OUD();
  
  SWC_CLR();
  if(stop) SWD_SET();
  else SWD_CLR();
  
  SWD_Delay();
  SWC_SET();
  SWD_Delay();
  
  return bRes;
}

void SWD_Idle(uint8_t cnt)
{
  volatile uint8_t i;
  
  SWD_SET();
  
  for(i = 0; i < cnt; i++)
  {
    SWC_CLR();
    SWD_Delay();
    SWC_SET();
    SWD_Delay();
  }
}

void SWD_ReadSWDID(char *pdata)
{	
  SWD_WriteByte(1, 0xae, 1);
  SWD_Idle(4);
  pdata[0] = SWD_ReadByte(1, 0);
  pdata[1] = SWD_ReadByte(0, 0);
  pdata[2] = SWD_ReadByte(0, 0);
  pdata[3] = SWD_ReadByte(0, 1);
  SWD_Idle(4);
}

// Reads the chip's 4-byte GUID (brother_yan, LGTISP v6.2).
void SWD_ReadGUID(char *guid)
{
  SWD_Idle(10);
  SWD_WriteByte(1, 0xa8, 1);
  SWD_Idle(4);
  guid[0] = SWD_ReadByte(1, 0);
  guid[1] = SWD_ReadByte(0, 0);
  guid[2] = SWD_ReadByte(0, 0);
  guid[3] = SWD_ReadByte(0, 1);
  SWD_Idle(4);
}

void SWD_SWDEN()
{
  SWD_WriteByte(1, 0xd0, 0);
  SWD_WriteByte(0, 0xaa, 0);
  SWD_WriteByte(0, 0x55, 0);
  SWD_WriteByte(0, 0xaa, 0);
  SWD_WriteByte(0, 0x55, 1);
  SWD_Idle(4);
}

void SWD_UnLock0()
{
  SWD_WriteByte(1, 0xf0, 0);
  SWD_WriteByte(0, 0x54, 0);
  SWD_WriteByte(0, 0x51, 0);
  SWD_WriteByte(0, 0x4a, 0);
  SWD_WriteByte(0, 0x4c, 1);
  SWD_Idle(4);
}

void SWD_UnLock1()
{
  SWD_WriteByte(1, 0xf0, 0);
  SWD_WriteByte(0, 0x00, 0);
  SWD_WriteByte(0, 0x00, 0);
  SWD_WriteByte(0, 0x00, 0);
  SWD_WriteByte(0, 0x00, 1);
  SWD_Idle(4);
}

void SWD_UnLock2()
{
  SWD_WriteByte(1, 0xf0, 0);
  SWD_WriteByte(0, 0x43, 0);
  SWD_WriteByte(0, 0x40, 0);
  SWD_WriteByte(0, 0x59, 0);
  SWD_WriteByte(0, 0x5d, 1);
  SWD_Idle(4);
}

void SWD_EEE_CSEQ(uint8_t ctrl, uint16_t addr)
{
  SWD_WriteByte(1, 0xb2, 0);
  SWD_WriteByte(0, (addr & 0xff), 0);
  SWD_WriteByte(0, ((ctrl & 0x3) << 6) | ((addr >> 8) & 0x3f), 0);
  SWD_WriteByte(0, (0xC0 | (ctrl >> 2)), 1);
  SWD_Idle(4);
}

void SWD_EEE_DSEQ(uint32_t data)
{
  SWD_WriteByte(1, 0xb2, 0);
  SWD_WriteByte(0, ((uint8_t *)&data)[0], 0);
  SWD_WriteByte(0, ((uint8_t *)&data)[1], 0);
  SWD_WriteByte(0, ((uint8_t *)&data)[2], 0);
  SWD_WriteByte(0, ((uint8_t *)&data)[3], 1);
  SWD_Idle(4);
}

uint8_t SWD_EEE_GetBusy()
{
  uint8_t res = 0;
  
  SWD_WriteByte(1, 0xaa, 1);
  SWD_Idle(8);
  SWD_ReadByte(1, 0);
  SWD_ReadByte(0, 0);
  res = SWD_ReadByte(0, 1);
  SWD_Idle(8);
  
  return res & 0x1;
}

void SWD_ChipErase()
{
  /* reset flash to 0xff */
  // My guess: this drives the flash access control register EECR
  SWD_EEE_CSEQ(0x00, 1);
  SWD_EEE_CSEQ(0x98, 1);
  SWD_EEE_CSEQ(0x9a, 1);
  delay(200);
  SWD_EEE_CSEQ(0x8a, 1);
  delay(20);
  SWD_EEE_CSEQ(0x88, 1);
  SWD_EEE_CSEQ(0x00, 1);
}

// Unlocks the read protection by erasing only the first 1 KB page of flash;
// the rest of the flash (with the emulated E2PROM) stays readable.
// Found by brother_yan (LGTISP v6.3).
void crack()
{
  SWD_EEE_CSEQ(0x00, 1);
  SWD_EEE_CSEQ(0x98, 1);
  SWD_EEE_CSEQ(0x92, 1); // erases the first page of flash (1024 bytes)
  delay(200);
  SWD_EEE_CSEQ(0x9e, 1); // unlock
  delay(200);
  SWD_EEE_CSEQ(0x8a, 1);
  delay(20);
  SWD_EEE_CSEQ(0x88, 1);
  SWD_EEE_CSEQ(0x00, 1);
}

uint32_t SWD_EEE_Read(uint16_t addr)
{
  uint32_t data;
  
  SWD_EEE_CSEQ(0xc0, addr);
  SWD_EEE_CSEQ(0xe0, addr);
  
  SWD_WriteByte(1, 0xaa, 1);
  ((uint8_t *)&data)[0] = SWD_ReadByte(1, 0);
  ((uint8_t *)&data)[1] = SWD_ReadByte(0, 0);
  ((uint8_t *)&data)[2] = SWD_ReadByte(0, 0);
  ((uint8_t *)&data)[3] = SWD_ReadByte(0, 1);
  SWD_Idle(4);
  
  return data;
}

void SWD_EEE_Write(uint32_t data, uint16_t addr)
{
  SWD_EEE_DSEQ(data);
  SWD_EEE_CSEQ(0x86, addr);
  SWD_EEE_CSEQ(0xc6, addr);
  SWD_EEE_CSEQ(0x86, addr);
}

// chip_erase: SWD_CONNECT, SWD_CHIP_ERASE or SWD_CRACK (see the header).
uint8_t SWD_UnLock(uint8_t chip_erase)
{
  char swdid[4];
  
  // {0x3e, 0xa2, 0x50, 0xe9}: locked, the first SWD session since power-on;
  // {0x3f, 0xa2, 0x50, 0xe9}: already unlocked by an earlier SWD session
  SWD_ReadSWDID(swdid);
  SWD_SWDEN();
  
  if (! (swdid[0] == 0x3e || swdid[0] == 0x3f)) // invalid device
    return 0;
  
  if (chip_erase == SWD_CONNECT) // nothing is erased: a locked chip stays locked
    return 1;
  
  if (swdid[0] == 0x3f && chip_erase == SWD_CRACK) // already unlocked
    return 1;
  
  if (swdid[0] == 0x3e) // first unlock
    SWD_UnLock0();
  
  if (chip_erase == SWD_CHIP_ERASE)
    SWD_ChipErase();
  else
    crack();
  
  if (swdid[0] == 0x3e) // first unlock
    {
      SWD_UnLock1();
      // now swdid[0] == 0x3f
      
      SWD_WriteByte(1, 0xb1, 0);
      SWD_WriteByte(0, 0x3d, 0);
      SWD_WriteByte(0, 0x60, 0);
      SWD_WriteByte(0, 0x0c, 0);
      SWD_WriteByte(0, 0x00, 0);
      SWD_WriteByte(0, 0x0f, 1);
      SWD_Idle(40);
      
      SWD_UnLock2();
    }
  SWD_Idle(40);
  
  SWD_WriteByte(1, 0xb1, 0);
  SWD_WriteByte(0, 0x0c, 0);
  SWD_WriteByte(0, 0x00, 0);
  SWD_WriteByte(0, 0x17, 1);
  SWD_Idle(40);
  
  char flag[2];
  SWD_WriteByte(1, 0xa9, 1);
  SWD_Idle(4);
  flag[0] = SWD_ReadByte(1, 0);
  flag[1] = SWD_ReadByte(0, 1);
  SWD_Idle(4);
  
  if (flag[1] == 0x20) // 0x60 does not get this command
    {
      SWD_WriteByte(1, 0xb1, 0);
      SWD_WriteByte(0, 0x3d, 0);
      SWD_WriteByte(0, 0x20, 0);
      SWD_WriteByte(0, 0x0c, 0);
      SWD_WriteByte(0, 0x00, 0);
      SWD_WriteByte(0, 0x0f, 1);
      SWD_Idle(40);
    }
  else if (flag[1] == 0x60) // returned when the reset pin is not connected
    {
    }
  else
    return 0;
  
  SWD_WriteByte(1, 0xb1, 0);
  SWD_WriteByte(0, 0x0d, 1);
  SWD_Idle(2);
  
  return 1;
}
