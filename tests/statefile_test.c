#include "statefile.h"
#include "ff.h"
#include "diskio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static FILE *disk;
static int writes_left=-1;
static unsigned char storage[BANKSTORE_CAPACITY],battery[BANKSTORE_RAM_MAX];
static unsigned char state[BANKSTORE_STATE_MAX],restored[BANKSTORE_STATE_MAX];
static int read_store(uint32_t p,void*d,uint32_t n) { if(p>sizeof(storage)||n>sizeof(storage)-p)return 0;memcpy(d,storage+p,n);return 1; }
static int write_store(uint32_t p,const void*d,uint32_t n) { if(p>sizeof(storage)||n>sizeof(storage)-p)return 0;memcpy(storage+p,d,n);return 1; }
static int read_ram(uint32_t p,void*d,uint32_t n) { if(p>sizeof(battery)||n>sizeof(battery)-p)return 0;memcpy(d,battery+p,n);return 1; }
static int write_ram(uint32_t p,const void*d,uint32_t n) { if(p>sizeof(battery)||n>sizeof(battery)-p)return 0;memcpy(battery+p,d,n);return 1; }
static const BankIO store={read_store,write_store},ram={read_ram,write_ram};
DSTATUS disk_initialize(BYTE d){return d?STA_NOINIT:0;}
DSTATUS disk_status(BYTE d){return disk_initialize(d);}
DRESULT disk_read(BYTE d,BYTE*b,LBA_t s,UINT n){return !d&&!fseek(disk,s*512,SEEK_SET)&&fread(b,512,n,disk)==n?RES_OK:RES_ERROR;}
DRESULT disk_write(BYTE d,const BYTE*b,LBA_t s,UINT n){
 if(writes_left==0)return RES_ERROR;
 if(writes_left>0)--writes_left;
 return !d&&!fseek(disk,s*512,SEEK_SET)&&fwrite(b,512,n,disk)==n?RES_OK:RES_ERROR;
}
DRESULT disk_ioctl(BYTE d,BYTE cmd,void*b){(void)b;return !d&&cmd==CTRL_SYNC&&!fflush(disk)?RES_OK:RES_PARERR;}
static void capture(unsigned size,unsigned seed) {
 for(unsigned i=0;i<sizeof(state);++i)state[i]=(i*37+seed)&255;
 for(unsigned i=0;i<size;++i)battery[i]=(i*13+seed)&255;
 assert(bank_save(&store,&ram,0x12345678,seed,state,sizeof(state),size));
}
static void restore(unsigned size,unsigned seed) {
 BankHeader h;
 memset(storage,0,sizeof(storage));memset(battery,0,sizeof(battery));memset(restored,0,sizeof(restored));
 assert(statefile_load(&store,"Test Game.gbc"));
 assert(bank_load(&store,&ram,0x12345678,restored,size,&h));
 assert(h.frames==seed);
 for(unsigned i=0;i<sizeof(restored);++i)assert(restored[i]==((i*37+seed)&255));
 for(unsigned i=0;i<size;++i)assert(battery[i]==((i*13+seed)&255));
}
int main(int argc,char**argv) {
 assert(argc==2);disk=fopen(argv[1],"r+b");assert(disk);
 unsigned sizes[]={0,512,2048,8192,32768,65536,131072};
 for(unsigned i=0;i<sizeof(sizes)/sizeof(*sizes);++i){
  capture(sizes[i],1);assert(statefile_save(&store,"Test Game.gbc"));restore(sizes[i],1);
  capture(sizes[i],2);assert(statefile_save(&store,"Test Game.gbc"));restore(sizes[i],2);
  capture(sizes[i],3);writes_left=0;assert(!statefile_save(&store,"Test Game.gbc"));writes_left=-1;restore(sizes[i],2);
  assert(!statefile_load(&store,"Other Game.gbc"));
 }
 /* Corrupt newest file; the preceding committed state must recover. */
 FATFS fs;FIL file;UINT n;unsigned zero=0;
 assert(f_mount(&fs,"",1)==FR_OK);
 assert(f_open(&file,"/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Save States/Test Game.gbc.jst",FA_WRITE)==FR_OK);
 assert(f_write(&file,&zero,4,&n)==FR_OK&&n==4);assert(f_close(&file)==FR_OK);f_mount(0,"",0);
 restore(131072,1);
 fclose(disk);
 puts("State files: all RAM sizes, overwrite, cold restore, write failure, wrong filename and corrupt-primary backup recovery passed");
 return 0;
}
