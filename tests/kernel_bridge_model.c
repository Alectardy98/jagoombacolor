/* Executes the same portable bridge/file code compiled into the kernel. */
#include "kernel_bridge_model.h"
#include "statebridge.h"
#include "game_config.h"
#include "ff.h"
#include "diskio.h"
#include <stdio.h>
#include <string.h>
unsigned char pReadCache[8192] __attribute__((aligned(8)));
static FILE *disk;
static FATFS fs;
static unsigned char *fram;
static int read_state(uint32_t p,void*d,uint32_t n){if(p>BANKSTORE_CAPACITY||n>BANKSTORE_CAPACITY-p)return 0;memcpy(d,fram+4*65536+p,n);return 1;}
static int write_state(uint32_t p,const void*d,uint32_t n){if(p>BANKSTORE_CAPACITY||n>BANKSTORE_CAPACITY-p)return 0;memcpy(fram+4*65536+p,d,n);return 1;}
static int read_meta(uint32_t p,void*d,uint32_t n){if(p>STATEBRIDGE_META_SIZE||n>STATEBRIDGE_META_SIZE-p)return 0;memcpy(d,fram+3*65536+p,n);return 1;}
static int write_meta(uint32_t p,const void*d,uint32_t n){if(p>STATEBRIDGE_META_SIZE||n>STATEBRIDGE_META_SIZE-p)return 0;memcpy(fram+3*65536+p,d,n);return 1;}
static int read_config(uint32_t p,void*d,uint32_t n){if(p>sizeof(GameConfig)||n>sizeof(GameConfig)-p)return 0;memcpy(d,fram+2*65536+p,n);return 1;}
static int write_config(uint32_t p,const void*d,uint32_t n){if(p>sizeof(GameConfig)||n>sizeof(GameConfig)-p)return 0;memcpy(fram+2*65536+p,d,n);return 1;}
static const BankIO config_io={read_config,write_config};
static const BankIO state_io={read_state,write_state},meta_io={read_meta,write_meta};
DWORD get_fattime(void){return ((DWORD)(2026-1980)<<25)|(1u<<21)|(1u<<16);}
DSTATUS disk_initialize(BYTE d){return d?STA_NOINIT:0;}
DSTATUS disk_status(BYTE d){return disk_initialize(d);}
DRESULT disk_read(BYTE d,BYTE*b,LBA_t s,UINT n){return !d&&!fseek(disk,s*512,SEEK_SET)&&fread(b,512,n,disk)==n?RES_OK:RES_ERROR;}
DRESULT disk_write(BYTE d,const BYTE*b,LBA_t s,UINT n){return !d&&!fseek(disk,s*512,SEEK_SET)&&fwrite(b,512,n,disk)==n?RES_OK:RES_ERROR;}
DRESULT disk_ioctl(BYTE d,BYTE cmd,void*b){(void)b;return !d&&cmd==CTRL_SYNC&&!fflush(disk)?RES_OK:RES_PARERR;}
int test_kernel_mount(const char *image,unsigned char *memory){fram=memory;disk=fopen(image,"r+b");return disk&&f_mount(&fs,"",1)==FR_OK;}
int test_kernel_export(void){return statebridge_export(&state_io,&meta_io,&config_io);}
int test_kernel_prepare(uint32_t game,const char *title){(void)game;return statebridge_prepare(&state_io,&meta_io,&config_io,title);}
void test_kernel_unmount(void){f_mount(0,"",0);if(disk)fclose(disk);disk=0;}
