#!/usr/bin/env python3
"""Exercise the actual kernel raw loader against disposable FAT volumes."""
from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
KERNEL=ROOT.parent/'omega-de-kernel'
loader=(KERNEL/'source/jagoomba_bridge.c').read_text().split('int jagoomba_load_battery(',1)[1]
loader='int jagoomba_load_battery('+loader
sizefn=(KERNEL/'source/ezkernelnew.c').read_text().split('static int Jagoomba_battery_size(',1)[1].split('/* Prompt only on a missing raw save.',1)[0]
sizefn='static int Jagoomba_battery_size('+sizefn
prefix='''#define main unused_test_main
#include "statefile_test.c"
#undef main
DWORD get_fattime(void){return (46u<<25)|(1u<<21)|(1u<<16);}
typedef uint32_t u32;typedef char TCHAR;
static FIL gfile;static char currentpath[]="/";
static int jagoomba_fram_transfer(unsigned first,uint32_t capacity,uint32_t offset,void *buf,uint32_t size,int write) {
 assert(first==0 && capacity==131072);return write ? write_ram(offset,buf,size) : read_ram(offset,buf,size);
}
'''
main='''
int main(int argc,char**argv) {
 assert(argc==2);disk=fopen(argv[1],"r+b");assert(disk);FATFS fs;assert(f_mount(&fs,"",1)==FR_OK);
 const unsigned sizes[]={0,512,2048,8192,32768,65536,131072};
 unsigned char original[131072];for(unsigned i=0;i<sizeof(original);++i)original[i]=(i*37+i/256)&255;
 /* Old container signatures are ordinary bytes, never detected or interpreted. */
 original[0]=0xd8;original[1]=0x31;original[2]=0xa7;original[3]=0x57;
 for(unsigned i=0;i<7;++i) {
   FIL f;UINT n;unsigned size=sizes[i];
   assert(f_open(&f,"raw.esv",FA_WRITE|FA_CREATE_ALWAYS)==FR_OK);
   assert(f_write(&f,original,size,&n)==FR_OK && n==size);assert(f_close(&f)==FR_OK);
   memset(battery,0xa5,sizeof(battery));assert(jagoomba_load_battery("raw.esv",size));
   assert(!memcmp(battery,original,size));
   for(unsigned j=size;j<sizeof(battery);++j)assert(battery[j]==0xa5);
 }
 memset(battery,0xa5,sizeof(battery));assert(jagoomba_load_battery("raw.esv",8192));
 assert(!memcmp(battery,original,8192));assert(battery[8192]==0xa5);
 assert(jagoomba_load_battery("absent.esv",131072));
 for(unsigned j=0;j<sizeof(battery);++j)assert(battery[j]==0);
 unsigned char header[0x150]={0};unsigned codes[]={0,1,2,3,4,5};unsigned expected[]={0,2048,8192,32768,131072,65536};
 for(unsigned i=0;i<6;++i) {
   FIL f;UINT n;header[0x147]=0x1b;header[0x149]=codes[i];
   assert(f_open(&f,"test.gbc",FA_WRITE|FA_CREATE_ALWAYS)==FR_OK);
   assert(f_write(&f,header,sizeof(header),&n)==FR_OK);f_close(&f);
   u32 size=0;assert(Jagoomba_battery_size("test.gbc",&size));assert(size==expected[i]);
 }
 f_mount(0,"",0);fclose(disk);puts("Raw cartridge imports: all sizes, literal bytes, padding ignored, missing-save initialization and header sizing passed");
}
'''
with tempfile.TemporaryDirectory() as d:
    t=Path(d);c=t/'test.c';c.write_text(prefix+loader+sizefn+main)
    subprocess.run(['cc','-std=c99','-fsanitize=address,undefined','-I'+str(ROOT/'tests'),'-I'+str(ROOT/'src'),'-I'+str(KERNEL/'source/ff15'),str(c),str(ROOT/'src/bankstore.c'),str(ROOT/'src/statefile.c'),str(KERNEL/'source/ff15/ff.c'),str(KERNEL/'source/ff15/ffunicode.c'),'-o',str(t/'test')],check=True)
    for fmt in (['mkfs.fat','-F','16'],['mkfs.fat','-F','32'],['mkfs.exfat']):
        disk=t/'disk.img'
        with disk.open('wb') as f:f.truncate(64*1024*1024)
        subprocess.run(fmt+[str(disk)],check=True,stdout=subprocess.DEVNULL)
        subprocess.run([str(t/'test'),str(disk)],check=True)
