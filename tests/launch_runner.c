/* Execute the compiled GBA binary in mGBA, with a source-backed DE bank model.
 * This models the kernel's command sequence, not physical bus timing. */
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/savedata.h>
#include <mgba/internal/arm/arm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kernel_bridge_model.h"
#include "bankstore.h"
static unsigned char banks[8][65536];
static struct GBA *gba;
static unsigned ime_on = 1, ime_start, ime_max;
static unsigned active, phase, pending, switches, protocol_errors;
static void (*original_store16)(struct ARMCore *, uint32_t, int16_t, int *);
#include "de_model.h"
static void store16(struct ARMCore *cpu, uint32_t address, int16_t value, int *cycles) {
    unsigned v = (uint16_t)value;
    if (address == 0x04000208) {
        unsigned now = mTimingCurrentTime(&gba->timing);
        if (ime_on && !v) ime_start = now;
        if (!ime_on && v && now - ime_start > ime_max) ime_max = now - ime_start;
        ime_on = !!v;
    }
    if (sd_store(cpu,address,v,cycles)) return;
    original_store16(cpu, address, value, cycles);
}
static void quiet(struct mLogger *l, int c, enum mLogLevel v, const char *f, va_list a) {
    (void)l; (void)c; (void)v; (void)f; (void)a;
}
static int compare(const char *path, struct mCore *core, int cache) {
    if (!path || path[0] == '-') return 0;
    FILE *f = fopen(path, "rb"); if (!f) return 999999;
    unsigned i = 0; int value, failures = 0;
    while ((value = fgetc(f)) != EOF) {
        unsigned actual = cache ? core->busRead8(core, 0x02038000 + i) : banks[i >> 16][i & 65535];
        if (actual != (unsigned)value) ++failures;
        ++i;
    }
    fclose(f); return failures;
}
static void check_custom_border(struct mCore *core) {
    const char *path=getenv("TEST_BORDER_EXPECT");if(!path)return;
    FILE *f=fopen(path,"rb");if(!f)exit(2);
    unsigned starts[]={0x0600c200,0x0600e800,0x0600ef80},sizes[]={8192,1792,128};
    for(unsigned j=0;j<3;++j)for(unsigned i=0;i<sizes[j];++i) {
        int expected=fgetc(f);unsigned actual=core->busRead8(core,starts[j]+i);
        if(expected<0 || actual!=(unsigned)expected) {
            fprintf(stderr,"Custom border differs at %08x: %02x != %02x\n",starts[j]+i,actual,expected);exit(1);
        }
    }
    fclose(f);puts("Custom border tiles, map and palette match .sgb");
}
#include "menu_checks.h"
int main(int argc, char **argv) {
    if (argc != 6) return 2;
    struct mLogger logger = {.log = quiet}; mLogSetDefaultLogger(&logger);
    struct mCore *core = mCoreFind(argv[1]); if (!core || !core->init(core)) return 2;
    mCoreInitConfig(core, NULL);
    color_t *pixels = calloc(240 * 160, sizeof(*pixels)); if (!pixels) return 2;
    core->setVideoBuffer(core, pixels, 240);
    if (!mCoreLoadFile(core, argv[1])) return 2;
    gba = core->board;
    GBASavedataForceType(&gba->memory.savedata, SAVEDATA_SRAM512);
    if (!mCoreLoadSaveFile(core, argv[2], true)) return 2;
    core->reset(core);
    if (getenv("TEST_RTC")) GBAHardwareInitRTC(&gba->memory.hw);
    FILE *input = fopen(argv[2], "rb"); if (!input) return 2;
    fread(banks, 1, 131072, input); fclose(input);
    memcpy(gba->memory.savedata.data, banks[0], 65536);
    struct ARMCore *cpu = core->cpu;
    original_store16 = cpu->memory.store16; cpu->memory.store16 = store16;
    original_load16 = cpu->memory.load16; cpu->memory.load16 = sd_load16;
    if(getenv("TEST_SD_IMAGE")) sd_image=fopen(getenv("TEST_SD_IMAGE"),"r+b");
    unsigned offset = strtoul(argv[3], NULL, 0);
    unsigned char first_rom[16384];
    FILE *combined=fopen(argv[1],"rb");if(!combined)return 2;
    fseek(combined,offset,SEEK_SET);
    if(fread(first_rom,1,sizeof(first_rom),combined)!=sizeof(first_rom))return 2;
    fclose(combined);
    const char *kernel_title=getenv("TEST_ROM_TITLE");if(!kernel_title)kernel_title="TESTROM.gbc";
    uint32_t kernel_game=bank_hash(2166136261u,first_rom,sizeof(first_rom));
    if(!test_kernel_mount(getenv("TEST_SD_IMAGE"),&banks[0][0]) || !test_kernel_prepare(kernel_game,kernel_title)) return 2;
    core->busWrite32(core, 0x0203fbfc, 0x08000000 + offset);
    const char args[] = "/PLUG/gbc.gba\0/TESTROM.gbc\0";
    for (unsigned i = 0; i < sizeof(args); ++i) core->busWrite8(core, 0x0203fc08+i, args[i]);
    for (int i = 0; i < 240; ++i) core->runFrame(core);
    unsigned long_frames = getenv("TEST_LONG_FRAMES") ? atoi(getenv("TEST_LONG_FRAMES")) : 0;
    for (unsigned i = 0; i < long_frames; ++i) {
        core->setKeys(core, ((i / 60) % 2) ? (i < 1560 ? 8 : 1) : 0);
        core->runFrame(core);
        /* Exclude startup/SGB reboot; measure steady gameplay and a save change. */
        if (i == 2399) ime_max = 0;
        if (i == 3000 && getenv("TEST_DIRTY"))
            core->busWrite8(core, 0x02038000, core->busRead8(core, 0x02038000) ^ 1);
        if (i % 600 == 599) {
            printf("gameplay frame=%u guest=%u max IRQ pause=%u cycles\n", i+1,
                core->busRead32(core, strtoul(argv[4], NULL, 0)), ime_max);
            if (getenv("TEST_SCREEN_DIR")) {
                char path[1024];
                snprintf(path, sizeof(path), "%s/frame-%05u.rgba", getenv("TEST_SCREEN_DIR"), i+1);
                FILE *f = fopen(path, "wb");
                if (!f) return 2;
                fwrite(pixels, sizeof(*pixels), 240*160, f); fclose(f);
            }
        }
    }
    check_custom_border(core);
    if(getenv("TEST_BORDER_SCREEN")) {
        FILE *shot=fopen(getenv("TEST_BORDER_SCREEN"),"wb");if(!shot)return 2;
        fwrite(pixels,sizeof(*pixels),240*160,shot);fclose(shot);
    }
    memcpy(banks[active], gba->memory.savedata.data, 65536);
    if (compare(getenv("TEST_PERSIST"), core, 0)) {
        fprintf(stderr, "Automatic save failed BEFORE opening any menu or saving a state\n");
        return 1;
    }
    if (getenv("TEST_REBOOT")) {
        cpu->memory.store16 = original_store16;
        core->reset(core);
        original_store16 = cpu->memory.store16;
        cpu->memory.store16 = store16;
        active = phase = 0;
        memcpy(gba->memory.savedata.data, banks[0], 65536);
        core->busWrite32(core, 0x0203fbfc, 0x08000000 + offset);
        for (unsigned i = 0; i < sizeof(args); ++i) core->busWrite8(core, 0x0203fc08+i, args[i]);
        for (int i = 0; i < 240; ++i) core->runFrame(core);
        memcpy(banks[active], gba->memory.savedata.data, 65536);
        if (compare(argv[5], core, 1) || compare(getenv("TEST_PERSIST"), core, 0)) {
            fprintf(stderr, "Save failed after emulated power cycle\n"); return 1;
        }
    }
    unsigned gameplay_ime_max = ime_max; /* Exclude explicit menu/state pauses. */
    if (getenv("TEST_MENU_SELECTION")) {
        unsigned selection = strtoul(getenv("TEST_MENU_SELECTION"), NULL, 0);
        unsigned items = strtoul(getenv("TEST_MENU_ITEMS"), NULL, 0);
        for (unsigned repeat = 0; repeat < 3; ++repeat) {
            core->setKeys(core, 256 | 512); /* L+R: open menu. */
            for (int i = 0; i < 30; ++i) core->runFrame(core);
            core->setKeys(core, 0);
            for (int i = 0; i < 90; ++i) core->runFrame(core);
            unsigned count = core->busRead32(core, items);
            if (core->busRead32(core, selection) != 0 || count < 8 || count > 16) {
                fprintf(stderr, "Menu corrupted: selection=%u items=%u PC=%08x\n",
                    core->busRead32(core, selection), count, cpu->gprs[15]); return 1;
            }
            core->setKeys(core, 128); /* Down: prove menu responds. */
            for (int i = 0; i < 2; ++i) core->runFrame(core);
            core->setKeys(core, 0);
            for (int i = 0; i < 10; ++i) core->runFrame(core);
            if (core->busRead32(core, selection) != 1) {
                fprintf(stderr, "Menu did not respond to Down\n"); return 1;
            }
            core->setKeys(core, 2); /* B: close menu. */
            for (int i = 0; i < 30; ++i) core->runFrame(core);
            core->setKeys(core, 0);
            for (int i = 0; i < 90; ++i) core->runFrame(core);
            unsigned before = core->busRead32(core, strtoul(argv[4], NULL, 0));
            for (int i = 0; i < 60; ++i) core->runFrame(core);
            unsigned after = core->busRead32(core, strtoul(argv[4], NULL, 0));
            if (core->busRead32(core, selection) != (unsigned)-1 || after - before < 20) {
                fprintf(stderr, "Gameplay did not resume after menu\n"); return 1;
            }
        }
        puts("Menu opened, responded, closed, and resumed gameplay three times");
    }
    if (getenv("TEST_STATE")) {
        unsigned workram = strtoul(getenv("TEST_WRAM"), NULL, 0);
        int color = atoi(getenv("TEST_COLOR"));
        for (unsigned i=0; i<32; ++i) {
            core->busWrite8(core, workram+0x100+i, 0x80+i);
            if (color) core->busWrite8(core, 0x0202e100+i, 0x40+i);
        }
        core->setKeys(core, 256 | 4); /* R+Select: raw save state. */
        for (int i = 0; i < 1200; ++i) core->runFrame(core);
        core->setKeys(core, 0);
        for (int i = 0; i < 30; ++i) core->runFrame(core);
        if (banks[4][0] != 'J' || banks[4][1] != 'G') { fprintf(stderr,"No committed state\n"); return 1; }
        /* Mutate the working RAM, let autosave persist it, then restore the state. */
        core->busWrite8(core, 0x02038000, 0xee);
        for (unsigned i=0; i<32; ++i) {
            core->busWrite8(core, workram+0x100+i, 0xee);
            if (color) core->busWrite8(core, 0x0202e100+i, 0xee);
        }
        for (int i = 0; i < 40; ++i) core->runFrame(core);
        if (getenv("TEST_POWER_STATE")) {
            /* Battery banks survive, state/config banks and all CPU/RAM do not. */
            memcpy(banks[active],gba->memory.savedata.data,65536);
            if(!test_kernel_export()) { fprintf(stderr,"Kernel state export failed\n");return 1; }
            memset(banks[2],0,6*65536);
            unsigned char battery_before[131072];memcpy(battery_before,banks,sizeof(battery_before));
            if(!test_kernel_prepare(kernel_game,kernel_title) || memcmp(battery_before,banks,sizeof(battery_before))) {
                fprintf(stderr,"Kernel preload failed or changed battery RAM\n");return 1;
            }
            cpu->memory.store16=original_store16;
            cpu->memory.load16=original_load16;
            core->setKeys(core,0); core->reset(core);
            if(getenv("TEST_RTC")) GBAHardwareInitRTC(&gba->memory.hw);
            cpu->memory.store16=store16; cpu->memory.load16=sd_load16;
            active=phase=sd_mode=0;
            memcpy(gba->memory.savedata.data,banks[0],65536);
            core->busWrite32(core,0x0203fbfc,0x08000000+offset);
            for(unsigned i=0;i<sizeof(args);++i) core->busWrite8(core,0x0203fc08+i,args[i]);
            for(int i=0;i<240;++i) core->runFrame(core);
            puts("Power cycle: kernel exported state, state FRAM erased, kernel reloaded state; battery banks unchanged");
        }
        core->setKeys(core, 256 | 8); /* R+Start: raw load state. */
        for (int i = 0; i < 1200; ++i) core->runFrame(core);
        core->setKeys(core, 0);
        for (int i = 0; i < 40; ++i) core->runFrame(core);
        for (unsigned i=0; i<32; ++i) {
            if (core->busRead8(core, workram+0x100+i) != 0x80+i ||
                (color && core->busRead8(core, 0x0202e100+i) != 0x40+i)) {
                fprintf(stderr, "Save state failed to restore emulated work RAM\n"); return 1;
            }
        }
    }
    if (getenv("TEST_MENU_SYMBOLS")) menu_full_check(core);
    if (getenv("TEST_MENU_SYMBOLS")) {
        const char *names[]={"palettebank","gammavalue","sgb_palette_number","novblankwait",
            "fpsenabled","stime","autostate","request_gb_type","auto_border","request_gba_mode",
            "doubletimer","g_lcdhack","custom_border_disabled"};
        const unsigned values[]={7,2,3,1,1,3,0,2,0,1,1,2,1};
        for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);++i)core->busWrite8(core,menu_symbol(names[i]),values[i]);
        unsigned joy=menu_read("joycfg")^0x400;
        core->busWrite32(core,menu_symbol("joycfg"),joy);
        menu_open();menu_close();
        memcpy(banks[active],gba->memory.savedata.data,65536);
        unsigned char battery_before[131072];memcpy(battery_before,banks,sizeof(battery_before));
        menu_require(test_kernel_export(),"config SD export");
        memset(banks[2],0,6*65536);
        menu_require(test_kernel_prepare(kernel_game,kernel_title),"config SD preload");
        menu_require(!memcmp(battery_before,banks,sizeof(battery_before)),"config leaves raw battery unchanged");
        cpu->memory.store16=original_store16;cpu->memory.load16=original_load16;
        core->setKeys(core,0);core->reset(core);
        if(getenv("TEST_RTC"))GBAHardwareInitRTC(&gba->memory.hw);
        cpu->memory.store16=store16;cpu->memory.load16=sd_load16;
        active=phase=sd_mode=0;memcpy(gba->memory.savedata.data,banks[0],65536);
        core->busWrite32(core,0x0203fbfc,0x08000000+offset);
        for(unsigned i=0;i<sizeof(args);++i)core->busWrite8(core,0x0203fc08+i,args[i]);
        for(int i=0;i<240;++i)core->runFrame(core);
        for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);++i) {
            unsigned value=core->busRead8(core,menu_symbol(names[i]));
            if(value!=values[i])fprintf(stderr,"Config %s expected %u got %u\n",names[i],values[i],value);
            menu_require(value==values[i],"cold boot restored setting");
        }
        menu_require(menu_read("joycfg")==joy,"cold boot restored button settings");
        puts("All per-game settings survived SD export, cleared FRAM, and full emulator reset");
        menu_exit_check(core);
    }

    memcpy(banks[active], gba->memory.savedata.data, 65536);
    unsigned frames = core->busRead32(core, strtoul(argv[4], NULL, 0));
    int cache_errors = compare(argv[5], core, 1);
    int save_errors = compare(getenv("TEST_PERSIST"), core, 0);
    printf("frames=%u; cache errors=%d; save errors=%d; bank switches=%u\n",frames,cache_errors,save_errors,switches);
    int ok = frames >= 30 && frames < 12000 + long_frames && !cache_errors && !save_errors && !active && !protocol_errors;
    if (getenv("TEST_MAX_IRQ_PAUSE") && gameplay_ime_max > strtoul(getenv("TEST_MAX_IRQ_PAUSE"), NULL, 0)) {
        fprintf(stderr, "Gameplay interrupt pause budget exceeded: %u cycles\n", gameplay_ime_max); ok = 0;
    }
    if(getenv("TEST_RUMBLE")) {
        if(!rumble_on || !rumble_off) { fprintf(stderr,"Missing rumble transitions\n");ok=0; }
    } else if(rumble_on && !getenv("TEST_ALLOW_RUMBLE")) { fprintf(stderr,"Non-rumble cartridge activated motor\n");ok=0; }
    cpu->memory.store16 = original_store16;
    cpu->memory.load16=original_load16;
    if(sd_image) fclose(sd_image);
    printf("SD reads=%u writes=%u rumble on=%u off=%u\n",sd_reads,sd_writes,rumble_on,rumble_off);
    test_kernel_unmount();
    core->deinit(core); free(pixels);
    return ok ? 0 : 1;
}
