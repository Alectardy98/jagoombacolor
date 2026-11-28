/* EZ-Flash Omega DE SD commands, adapted from omega-de-kernel/Ezcard_OP.c.
 * Source-backed protocol, not a substitute for physical hardware validation. */
#include <stdint.h>
#include "ff.h"
#include "diskio.h"
#define RAMCODE __attribute__((section(".ewram"), noinline))
#define REG(a) (*(volatile uint16_t *)(a))
static void RAMCODE unlock(void) {
    REG(0x09fe0000)=0xd200; REG(0x08000000)=0x1500;
    REG(0x08020000)=0xd200; REG(0x08040000)=0x1500;
}
static void RAMCODE control(unsigned value) {
    unlock(); REG(0x09400000)=value; REG(0x09fc0000)=0x1500;
}
static int RAMCODE wait_ready(void) {
    for(unsigned n=0;n<0x100000;++n) if(REG(0x09e00000)!=0xeee1) return 1;
    return 0;
}
static void RAMCODE command(uint32_t sector, unsigned write) {
    unlock(); REG(0x09600000)=sector; REG(0x09620000)=sector>>16;
    REG(0x09640000)=1|(write?0x8000:0); REG(0x09fc0000)=0x1500;
}
static int RAMCODE sector_io(uint32_t sector, uint8_t *bytes, int write) {
    int ok;
    unsigned ime=REG(0x04000208); REG(0x04000208)=0;
    control(1);
    if(write) {
        control(3);
        for(unsigned i=0;i<256;++i) REG(0x09e00000+i*2)=bytes[i*2]|((unsigned)bytes[i*2+1]<<8);
        command(sector,1); ok=wait_ready();
        /* Preserve the reference driver's post-write settling interval. */
        for(volatile unsigned delay=0;delay<3000;++delay) {}
    } else {
        command(sector,0); control(3); ok=wait_ready(); control(1);
        if(ok) for(unsigned i=0;i<256;++i) {
            unsigned word=REG(0x09e00000+i*2); bytes[i*2]=word; bytes[i*2+1]=word>>8;
        }
    }
    control(0); /* Also restore normal mapping after a timeout. */
    REG(0x04000208)=ime;
    return ok;
}
DSTATUS disk_status(BYTE drive) { return drive?STA_NOINIT:0; }
DSTATUS disk_initialize(BYTE drive) { return disk_status(drive); }
DRESULT disk_read(BYTE drive,BYTE *buffer,LBA_t sector,UINT count) {
    if(drive || !count) return RES_PARERR;
    while(count--) { if(!sector_io(sector++,buffer,0)) return RES_ERROR; buffer+=512; }
    return RES_OK;
}
DRESULT disk_write(BYTE drive,const BYTE *buffer,LBA_t sector,UINT count) {
    if(drive || !count) return RES_PARERR;
    while(count--) { if(!sector_io(sector++,(uint8_t *)buffer,1)) return RES_ERROR; buffer+=512; }
    return RES_OK;
}
DRESULT disk_ioctl(BYTE drive,BYTE command,void *buffer) {
    (void)buffer;
    return !drive && command==CTRL_SYNC ? RES_OK : RES_PARERR;
}
