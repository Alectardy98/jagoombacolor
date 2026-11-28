#define main statefile_test_main
#include "statefile_test.c"
#undef main
#include "statebridge.h"
static unsigned char metadata[STATEBRIDGE_META_SIZE];
static int corrupt_metadata_read;
static int meta_read(uint32_t p,void*d,uint32_t n){if(p>sizeof(metadata)||n>sizeof(metadata)-p)return 0;memcpy(d,metadata+p,n);if(corrupt_metadata_read && p==0 && n)((unsigned char*)d)[0]^=2;return 1;}
static int meta_write(uint32_t p,const void*d,uint32_t n){if(p>sizeof(metadata)||n>sizeof(metadata)-p)return 0;memcpy(metadata+p,d,n);return 1;}
static const BankIO meta={meta_read,meta_write};
int main(int argc,char **argv) {
 assert(argc==2);disk=fopen(argv[1],"r+b");assert(disk);
 assert(statebridge_prepare(&store,&meta,"Game A.gb"));
 capture(131072,7);
 assert(statebridge_export(&store,&meta));
 /* Load current battery data independently; preloading state must not rewind it. */
 memset(battery,0xa6,sizeof(battery));memset(storage,0,sizeof(storage));
 assert(statebridge_prepare(&store,&meta,"Game A.gb"));
 for(unsigned i=0;i<sizeof(battery);++i)assert(battery[i]==0xa6);
 BankHeader h;assert(bank_validate(&store,&h)&&h.frames==7);
 assert(bank_load(&store,&ram,0x12345678,restored,sizeof(battery),&h));
 for(unsigned i=0;i<sizeof(battery);++i)assert(battery[i]==((i*13+7)&255));
 /* Changing games exports A, clears the slot, and never offers A's state to B. */
 assert(statebridge_prepare(&store,&meta,"Game B.gbc"));
 assert(!bank_validate(&store,&h));
 capture(32768,8);
 assert(bank_save(&store,&ram,0x87654321,8,state,sizeof(state),32768));
 assert(statebridge_export(&store,&meta));
 assert(statebridge_prepare(&store,&meta,"Game A.gb"));
 assert(bank_validate(&store,&h)&&h.game==0x12345678&&h.frames==7);
 /* A failed export must block switching games and retain both state and context. */
 capture(131072,9);unsigned char before[sizeof(metadata)];memcpy(before,metadata,sizeof(before));
 writes_left=0;assert(!statebridge_prepare(&store,&meta,"Game B.gbc"));writes_left=-1;
 assert(!memcmp(before,metadata,sizeof(before))&&bank_validate(&store,&h)&&h.frames==9);

 /* Every GB/GBC extension qualifies; other file types leave FRAM untouched. */
 assert(statebridge_is_gb_file("Homebrew.GB"));
 assert(statebridge_is_gb_file("Unknown hack.gBc"));
 assert(!statebridge_is_gb_file("Game.gba"));
 assert(!statebridge_is_gb_file("Game.gb.bak"));
 assert(!statebridge_is_gb_file("g"));
 assert(!statebridge_is_gb_file("Game.g"));
 memcpy(before,metadata,sizeof(before));
 assert(statebridge_prepare(&store,&meta,"Game.gba"));
 assert(!memcmp(before,metadata,sizeof(before)));
 /* Export uses filename even when the state's ROM hash is entirely different. */
 const char *longname="The Legend of Zelda - Link's Awakening DX.gBc";
 assert(statebridge_prepare(&store,&meta,longname));
 assert(bank_save(&store,&ram,0xdeadbeef,42,state,sizeof(state),32768));
 assert(statebridge_export(&store,&meta));
 memset(storage,0,sizeof(storage));
 assert(statebridge_prepare(&store,&meta,longname));
 assert(bank_validate(&store,&h)&&h.game==0xdeadbeef&&h.frames==42);
 /* Same prefix, distinct full filename; no 31-byte truncation collisions. */
 assert(statebridge_prepare(&store,&meta,"The Legend of Zelda - Link's Awakening.gb"));
 assert(!bank_validate(&store,&h));
 char longest[248];memset(longest,'L',244);strcpy(longest+244,".gb");
 assert(statebridge_prepare(&store,&meta,longest));
 capture(131072,43);assert(statebridge_export(&store,&meta));
 memset(storage,0,sizeof(storage));assert(statebridge_prepare(&store,&meta,longest));
 assert(bank_validate(&store,&h)&&h.frames==43);
 assert(!statebridge_prepare(&store,&meta,"folder\\Game.gb"));
 /* Do not launch when context reads back damaged, even if byte writes reported success. */
 corrupt_metadata_read=1;
 assert(!statebridge_prepare(&store,&meta,"Readback.gb"));
 corrupt_metadata_read=0;
 fclose(disk);puts("Kernel bridge: separate battery/state banks, cold preload, game switching, failed-export retention, extension routing and filename-only export passed");
}
