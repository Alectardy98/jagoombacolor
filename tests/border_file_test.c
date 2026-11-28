#define main unused_statefile_main
#include "statefile_test.c"
#undef main
#include "custom_border_format.h"
int jagoomba_read_border(const char *,CustomBorderSlot *);
DWORD get_fattime(void){return ((DWORD)(2026-1980)<<25)|(1u<<21)|(1u<<16);}
static void write_border(const char *name,const void *data,unsigned size) {
 FIL f;UINT n;assert(f_open(&f,name,FA_CREATE_ALWAYS|FA_WRITE)==FR_OK);
 assert(f_write(&f,data,size,&n)==FR_OK&&n==size);assert(f_close(&f)==FR_OK);
}
int main(int argc,char **argv) {
 assert(argc==2);disk=fopen(argv[1],"r+b");assert(disk);
 FATFS fs;assert(f_mount(&fs,"",1)==FR_OK);
 f_mkdir("/SYSTEM");f_mkdir("/SYSTEM/GOOMBA COLOR EXTRAS");assert(f_mkdir("/SYSTEM/GOOMBA COLOR EXTRAS/SGB Borders")==FR_OK);
 CustomBorderSlot slot;unsigned char data[CUSTOM_BORDER_SIZE]={0};
 assert(!jagoomba_read_border("Missing.gbc",&slot)&&slot.size==0);
 /* Exercise all planar bits plus palette and horizontal/vertical flip bits. */
 data[0]=0x80;data[1]=0x40;data[16]=0x20;data[17]=0x10;
 data[0x2000]=7;data[0x2001]=0xdc;data[0x2702]=0x34;data[0x2703]=0x12;
 write_border(CUSTOM_BORDER_FOLDER "Pokemon Crystal.sgb",data,sizeof(data));
 assert(jagoomba_read_border("Pokemon Crystal.GBC",&slot));
 assert(slot.size==CUSTOM_BORDER_SIZE&&!memcmp(slot.data,data,sizeof(data)));
 assert(slot.hash==custom_border_hash(slot.data));
 uint32_t tiles[2048];uint16_t map[896],pal[64];
 custom_border_decode(slot.data,tiles,map,pal);
 assert(tiles[0]==0x8421&&map[0]==0x4c17&&pal[1]==0x1234);
 write_border(CUSTOM_BORDER_FOLDER "Bad.sgb",data,12);
 assert(!jagoomba_read_border("Bad.gb",&slot)&&slot.size==0);
 data[0x2001]|=1;write_border(CUSTOM_BORDER_FOLDER "Bad.sgb",data,sizeof(data));
 assert(!jagoomba_read_border("Bad.gbc",&slot)&&slot.size==0);
 data[0x2001]&=~1;
 write_border(CUSTOM_BORDER_FOLDER "The Legend of Zelda - Link's Awakening DX.sgb",data,sizeof(data));
 assert(jagoomba_read_border("The Legend of Zelda - Link's Awakening DX.gbc",&slot));
 assert(!jagoomba_read_border("The Legend of Zelda - Link's Awakening.gb",&slot));
 assert(f_mount(0,"",0)==FR_OK);fclose(disk);
 puts("Border loader: filename match, absent/invalid files, tile conversion, flips and palettes passed");
}
