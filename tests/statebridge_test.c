#define main statefile_test_main
#include "statefile_test.c"
#undef main
#include "statebridge.h"
#include "configfile.h"
#include "game_config.h"
static unsigned char metadata[STATEBRIDGE_META_SIZE];
static int corrupt_metadata_read;
static int meta_read(uint32_t p,void*d,uint32_t n){if(p>sizeof(metadata)||n>sizeof(metadata)-p)return 0;memcpy(d,metadata+p,n);if(corrupt_metadata_read && p==0 && n)((unsigned char*)d)[0]^=2;return 1;}
static int meta_write(uint32_t p,const void*d,uint32_t n){if(p>sizeof(metadata)||n>sizeof(metadata)-p)return 0;memcpy(metadata+p,d,n);return 1;}
static const BankIO meta={meta_read,meta_write};
static GameConfig configuration;
static int cfg_read(uint32_t p,void*d,uint32_t n){if(p>32||n>32-p)return 0;memcpy(d,(char*)&configuration+p,n);return 1;}
static int cfg_write(uint32_t p,const void*d,uint32_t n){if(p>32||n>32-p)return 0;memcpy((char*)&configuration+p,d,n);return 1;}
static const BankIO cfg={cfg_read,cfg_write};
static void config_tests(void) {
 FATFS fs;
 memset(metadata,0,sizeof(metadata));memset(storage,0,sizeof(storage));
 assert(statebridge_prepare(&store,&meta,&cfg,"Settings A.gb"));
 configuration=(GameConfig){.joycfg=0x1234,.palette=8,.gamma=2,.sgb_palette=3,.vsync=1,.fps=1,
 .sleep=3,.gb_type=2,.auto_border=1,.gba_mode=1,.timer=2,.lcd=3,.custom_border_off=1};
 game_config_seal(&configuration);GameConfig expected=configuration;
 unsigned char battery_copy[sizeof(battery)];memcpy(battery_copy,battery,sizeof(battery));
 assert(statebridge_export(&store,&meta,&cfg)); /* No state exists; config still exports. */
 memset(&configuration,0,sizeof(configuration));
 assert(configfile_prepare(&cfg,"Settings A.gb"));assert(!memcmp(&configuration,&expected,32));
 assert(statebridge_prepare(&store,&meta,&cfg,"Settings B.gbc"));assert(configuration.magic==0);
 assert(statebridge_prepare(&store,&meta,&cfg,"Settings A.gb"));assert(!memcmp(&configuration,&expected,32));
 configuration.gamma=3;game_config_seal(&configuration);assert(statebridge_export(&store,&meta,&cfg));
 assert(f_mount(&fs,"",1)==FR_OK);
 FIL f;UINT written;assert(f_open(&f,GAME_CONFIG_FOLDER "Settings A.gb.jcfg",FA_WRITE|FA_CREATE_ALWAYS)==FR_OK);
 assert(f_write(&f,"bad",3,&written)==FR_OK);assert(f_close(&f)==FR_OK);f_mount(0,"",0);
 assert(configfile_prepare(&cfg,"Settings A.gb"));assert(!memcmp(&configuration,&expected,32));
 assert(!memcmp(battery_copy,battery,sizeof(battery)));
 configuration.hash^=1;assert(!statebridge_export(&store,&meta,&cfg));
 memset(metadata,0,sizeof(metadata));memset(storage,0,sizeof(storage));
 puts("Per-game settings: export without state, cold reload, game separation, corrupt-primary fallback and battery isolation passed");
}
int main(int argc,char **argv) {
 assert(argc==2);disk=fopen(argv[1],"r+b");assert(disk);
 config_tests();
 assert(statebridge_prepare(&store,&meta,0,"Game A.gb"));
 capture(131072,7);
 assert(statebridge_export(&store,&meta,0));
 /* Load current battery data independently; preloading state must not rewind it. */
 memset(battery,0xa6,sizeof(battery));memset(storage,0,sizeof(storage));
 assert(statebridge_prepare(&store,&meta,0,"Game A.gb"));
 for(unsigned i=0;i<sizeof(battery);++i)assert(battery[i]==0xa6);
 BankHeader h;assert(bank_validate(&store,&h)&&h.frames==7);
 assert(bank_load(&store,&ram,0x12345678,restored,sizeof(battery),&h));
 for(unsigned i=0;i<sizeof(battery);++i)assert(battery[i]==((i*13+7)&255));
 /* Changing games exports A, clears the slot, and never offers A's state to B. */
 assert(statebridge_prepare(&store,&meta,0,"Game B.gbc"));
 assert(!bank_validate(&store,&h));
 capture(32768,8);
 assert(bank_save(&store,&ram,0x87654321,8,state,sizeof(state),32768));
 assert(statebridge_export(&store,&meta,0));
 assert(statebridge_prepare(&store,&meta,0,"Game A.gb"));
 assert(bank_validate(&store,&h)&&h.game==0x12345678&&h.frames==7);
 /* A failed export must block switching games and retain both state and context. */
 capture(131072,9);unsigned char before[sizeof(metadata)];memcpy(before,metadata,sizeof(before));
 writes_left=0;assert(!statebridge_prepare(&store,&meta,0,"Game B.gbc"));writes_left=-1;
 assert(!memcmp(before,metadata,sizeof(before))&&bank_validate(&store,&h)&&h.frames==9);

 /* Every GB/GBC extension qualifies; other file types leave FRAM untouched. */
 assert(statebridge_is_gb_file("Homebrew.GB"));
 assert(statebridge_is_gb_file("Unknown hack.gBc"));
 assert(!statebridge_is_gb_file("Game.gba"));
 assert(!statebridge_is_gb_file("Game.gb.bak"));
 assert(!statebridge_is_gb_file("g"));
 assert(!statebridge_is_gb_file("Game.g"));
 memcpy(before,metadata,sizeof(before));
 assert(statebridge_prepare(&store,&meta,0,"Game.gba"));
 assert(!memcmp(before,metadata,sizeof(before)));
 /* Export uses filename even when the state's ROM hash is entirely different. */
 const char *longname="The Legend of Zelda - Link's Awakening DX.gBc";
 assert(statebridge_prepare(&store,&meta,0,longname));
 assert(bank_save(&store,&ram,0xdeadbeef,42,state,sizeof(state),32768));
 assert(statebridge_export(&store,&meta,0));
 memset(storage,0,sizeof(storage));
 assert(statebridge_prepare(&store,&meta,0,longname));
 assert(bank_validate(&store,&h)&&h.game==0xdeadbeef&&h.frames==42);
 /* Same prefix, distinct full filename; no 31-byte truncation collisions. */
 assert(statebridge_prepare(&store,&meta,0,"The Legend of Zelda - Link's Awakening.gb"));
 assert(!bank_validate(&store,&h));
 char longest[248];memset(longest,'L',244);strcpy(longest+244,".gb");
 assert(statebridge_prepare(&store,&meta,0,longest));
 capture(131072,43);assert(statebridge_export(&store,&meta,0));
 memset(storage,0,sizeof(storage));assert(statebridge_prepare(&store,&meta,0,longest));
 assert(bank_validate(&store,&h)&&h.frames==43);
 assert(!statebridge_prepare(&store,&meta,0,"folder\\Game.gb"));
 /* Do not launch when context reads back damaged, even if byte writes reported success. */
 corrupt_metadata_read=1;
 assert(!statebridge_prepare(&store,&meta,0,"Readback.gb"));
 corrupt_metadata_read=0;
 /* One ROM, three independent state histories. Metadata owns pending exports. */
 memset(metadata,0,sizeof(metadata));memset(storage,0,sizeof(storage));
 for(unsigned user=1;user<=3;++user){assert(statebridge_prepare_user(&store,&meta,0,"Shared Game.gbc",user));assert(!bank_validate(&store,&h));capture(131072,user*100);}
 assert(statebridge_export(&store,&meta,0));
 for(unsigned user=1;user<=3;++user){assert(statebridge_prepare_user(&store,&meta,0,"Shared Game.gbc",user));assert(bank_validate(&store,&h)&&h.frames==user*100);}
 unsigned char owned[sizeof(metadata)];memcpy(owned,metadata,sizeof(owned));capture(131072,999);
 writes_left=0;assert(!statebridge_prepare_user(&store,&meta,0,"Shared Game.gbc",1));writes_left=-1;
 assert(!memcmp(owned,metadata,sizeof(owned))&&bank_validate(&store,&h)&&h.frames==999);
 assert(statebridge_export(&store,&meta,0));assert(statebridge_prepare_user(&store,&meta,0,"Shared Game.gbc",1));assert(bank_validate(&store,&h)&&h.frames==100);
 assert(statebridge_prepare_user(&store,&meta,0,"Shared Game.gbc",3));assert(bank_validate(&store,&h)&&h.frames==999);
 assert(!statebridge_prepare_user(&store,&meta,0,"Shared Game.gbc",0));assert(!statebridge_prepare_user(&store,&meta,0,"Shared Game.gbc",4));
 puts("Three-user state isolation, pending-owner export and failed-export retention passed");
 fclose(disk);puts("Kernel bridge: separate battery/state banks, cold preload, game switching, failed-export retention, extension routing and filename-only export passed");
}
