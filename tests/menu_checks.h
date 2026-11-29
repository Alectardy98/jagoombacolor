/* Input-driven checks for the cartridge menu. Symbols come from the tested ELF. */
static struct mCore *menu_core;
static unsigned menu_symbol(const char *name) {
    FILE *f = fopen(getenv("TEST_MENU_SYMBOLS"), "r");
    char symbol[128]; unsigned address;
    if (!f) exit(2);
    while (fscanf(f, "%127s %x", symbol, &address) == 2) {
        if (!strcmp(name, symbol)) { fclose(f); return address; }
    }
    fprintf(stderr, "Missing menu symbol %s\n", name); exit(2);
}
static unsigned menu_read(const char *name) { return menu_core->busRead32(menu_core, menu_symbol(name)); }
static void menu_require(int condition, const char *message) {
    if (!condition) { fprintf(stderr, "MENU FAIL: %s\n", message); exit(1); }
}
static void menu_frames(unsigned frames) { while (frames--) menu_core->runFrame(menu_core); }
static void menu_tap(unsigned key) {
    menu_core->setKeys(menu_core, key); menu_frames(2);
    menu_core->setKeys(menu_core, 0); menu_frames(24);
}
static void menu_choose(unsigned index) {
    for (unsigned tries = 0; menu_read("selected") != index && tries < 20; ++tries) menu_tap(128);
    menu_require(menu_read("selected") == index, "menu navigation");
}
static void menu_cycle(const char *name, unsigned count, int word) {
    unsigned address = menu_symbol(name);
    unsigned before = word ? menu_core->busRead32(menu_core,address) : menu_core->busRead8(menu_core,address);
    menu_tap(1);
    unsigned after = word ? menu_core->busRead32(menu_core,address) : menu_core->busRead8(menu_core,address);
    menu_require(after != before, name);
    for (unsigned i=1; i<count; ++i) menu_tap(1);
    after = word ? menu_core->busRead32(menu_core,address) : menu_core->busRead8(menu_core,address);
    menu_require(after == before, name);
    printf("Menu setting cycled: %s\n", name);
}
static void menu_open(void) {
    menu_tap(768); menu_frames(90);
    menu_require(menu_read("main_ui_selection") == 0, "open menu");
    menu_require(menu_read("mainmenuitems") == 11, "cartridge menu item count");
    if(getenv("TEST_MENU_SCREEN")) {
        const void *buffer; size_t stride; menu_core->getPixels(menu_core,&buffer,&stride);
        FILE *shot=fopen(getenv("TEST_MENU_SCREEN"),"wb");menu_require(shot!=NULL,"menu screenshot file");
        for(unsigned y=0;y<160;++y)fwrite((const color_t*)buffer+y*stride,sizeof(color_t),240,shot);
        fclose(shot);
        printf("Menu video: DISPCNT=%04x WININ=%04x WINOUT=%04x BG2=%04x BG3=%04x ui=%08x x=%u\n",
            menu_core->busRead16(menu_core,0x04000000),menu_core->busRead16(menu_core,0x04000048),menu_core->busRead16(menu_core,0x0400004a),menu_core->busRead16(menu_core,0x0400000c),menu_core->busRead16(menu_core,0x0400000e),menu_read("ui_border_visible"),menu_read("ui_x"));
    }

}
static void menu_close(void) {
    menu_tap(2); menu_frames(90);
    menu_require(menu_read("main_ui_selection") == (unsigned)-1, "close menu");
    unsigned before=menu_read("frametotal"); menu_frames(60);
    menu_require(menu_read("frametotal") - before >= 20, "resume game");
}
static void menu_full_check(struct mCore *core) {
    menu_core=core;
    unsigned sd_guard=getenv("TEST_SD_STACK")?menu_symbol("sd_stack_start"):0;
    if(sd_guard) for(unsigned i=0;i<32;++i) core->busWrite8(core,sd_guard+i,0xa5);
    if (getenv("TEST_MENU_FLUSH")) {
        unsigned size=menu_read("raw_ram_size");
        unsigned group_address=menu_symbol("group");
        unsigned char old[32768];
        if(size>sizeof(old)) size=sizeof(old);
        for(unsigned i=0;i<size;++i) {
            old[i]=core->busRead8(core,0x02038000+i);
            core->busWrite8(core,0x02038000+i,old[i]^0x5a);
        }
        ime_max=0;
        menu_open();
        menu_frames(600); /* Allow a fully dirty cache to drain in both builds. */
        unsigned pause=ime_max;
        unsigned offset=core->busRead32(core,group_address)*32768;
        for(unsigned i=0;i<size;++i) {
            unsigned address=offset+i;
            unsigned saved=(address>>16)==active ? core->busRead8(core,0x0e000000+(address&65535)) : banks[address>>16][address&65535];
            if(saved!=core->busRead8(core,0x02038000+i)) {
                fprintf(stderr,"Dirty menu mismatch i=%u saved=%02x cache=%02x group=%u active=%u error=%u ready=%u PC=%08x SP=%08x\n",i,saved,core->busRead8(core,0x02038000+i),offset/32768,active,menu_read("raw_save_error"),menu_read("ready"),((struct ARMCore*)core->cpu)->gprs[15],((struct ARMCore*)core->cpu)->gprs[13]);
                menu_require(0,"menu entry flushes dirty battery cache");
            }
        }
        printf("Dirty menu-entry flush: %u bytes; max IRQ pause=%u cycles; rtc=%u\n",size,pause,core->busRead8(core,menu_symbol("rtc")));
        fflush(stdout);
        if(getenv("TEST_MENU_PAUSE_LIMIT")) menu_require(pause<=strtoul(getenv("TEST_MENU_PAUSE_LIMIT"),NULL,0),"menu entry IRQ pause budget");
        for(unsigned i=0;i<size;++i) core->busWrite8(core,0x02038000+i,old[i]);
        menu_close();
    }
    menu_open();
    menu_cycle("autoB",3,0); menu_choose(1); menu_cycle("autoA",3,0);
    menu_choose(2); menu_tap(1); /* Display */
    menu_require(menu_read("selected")==0,"display submenu");
    unsigned palette=menu_read("palettebank");
    menu_tap(1); menu_tap(128); menu_tap(2);
    menu_require(menu_read("palettebank")!=palette,"palette chooser");
    menu_tap(1); menu_tap(64); menu_tap(2);
    menu_require(menu_read("palettebank")==palette,"palette restore");
    menu_choose(1); menu_cycle("gammavalue",5,0);
    menu_choose(2); menu_cycle("sgb_palette_number",4,0);
    menu_tap(2); /* Back to main */
    menu_choose(3); menu_tap(1); /* Other settings */
    const char *settings[]={"novblankwait","fpsenabled","stime","joycfg","autostate","request_gb_type","auto_border","request_gba_mode"};
    const unsigned counts[]={3,2,4,2,2,4,2,2};
    for(unsigned i=0;i<8;++i) { menu_choose(i); menu_cycle(settings[i],counts[i],i==3); }
    menu_choose(8);
    menu_tap(1);
    menu_require(menu_read("custom_border_disabled")==1,"custom border switched off");
    menu_require(menu_read("custom_border_enabled")==0,"custom renderer disabled");
    if(getenv("TEST_BORDER_EXPECT")) menu_require(!(core->busRead8(core,menu_symbol("ui_border_visible"))&2),"custom layer hidden");
    menu_tap(2); menu_close();
    unsigned cfg_byte=active==2?core->busRead8(core,0x0e000018):banks[2][24];
    menu_require(cfg_byte==1,"custom border off preference persisted");
    menu_open();menu_choose(3);menu_tap(1);menu_choose(8);
    menu_tap(1);
    menu_require(menu_read("custom_border_disabled")==0,"custom border switched on");
    check_custom_border(core);
    menu_tap(2);
    menu_choose(4); menu_tap(1); /* Speed hacks */
    menu_cycle("doubletimer",2,0);
    menu_choose(1); menu_cycle("g_lcdhack",4,0);
    menu_tap(2);
    puts("All display, input, other-settings and speed-hack options exercised");

    /* Capture while paused: compare the entire active battery cache plus GB
     * work RAM and GBC extra RAM after Save State / Load State menu entries. */
    unsigned wram=menu_symbol("XGB_RAM");
    unsigned char battery[32768], work[8192], extra[24576];
    unsigned battery_size=menu_read("raw_ram_size");
    if(battery_size>sizeof(battery)) battery_size=sizeof(battery);
    int color=core->busRead8(core,menu_symbol("gbc_mode"));
    for(unsigned i=0;i<battery_size;++i) battery[i]=core->busRead8(core,0x02038000+i);
    for(unsigned i=0;i<sizeof(work);++i) work[i]=core->busRead8(core,wram+i);
    for(unsigned i=0;i<sizeof(extra);++i) extra[i]=core->busRead8(core,0x0202e000+i);
    menu_choose(5); menu_tap(1); menu_frames(1200);
    menu_require(core->busRead32(core,menu_symbol("raw_save_error"))==0,"save state I/O");
    for(unsigned i=0;i<battery_size;++i) core->busWrite8(core,0x02038000+i,battery[i]^0x5a);
    for(unsigned i=0;i<sizeof(work);++i) core->busWrite8(core,wram+i,work[i]^0x5a);
    if(color) for(unsigned i=0;i<sizeof(extra);++i) core->busWrite8(core,0x0202e000+i,extra[i]^0x5a);
    menu_choose(6); menu_tap(1); menu_frames(1200);
    for(unsigned i=0;i<battery_size;++i) menu_require(core->busRead8(core,0x02038000+i)==battery[i],"state battery restoration");
    for(unsigned i=0;i<sizeof(work);++i) menu_require(core->busRead8(core,wram+i)==work[i],"state GB RAM restoration");
    if(color)
        for(unsigned i=0;i<sizeof(extra);++i) menu_require(core->busRead8(core,0x0202e000+i)==extra[i],"state GBC RAM restoration");
    check_custom_border(core);
    puts("Menu Save State / Load State restored all checked memory");
    if(sd_guard) for(unsigned i=0;i<32;++i) menu_require(core->busRead8(core,sd_guard+i)==0xa5,"SD stack guard");
    menu_choose(7); menu_tap(1); menu_frames(90); /* Manage SRAM */
    menu_require(menu_read("main_ui_selection")==7,"manage SRAM returns");
    menu_close();
    menu_open(); menu_choose(8); /* Sleep: stop at the actual BIOS Stop instruction. */
    struct ARMCore *cpu=core->cpu;
    core->setKeys(core,1);
    unsigned steps, suspend_address=menu_symbol("suspend");
    for(steps=0;steps<30000000;++steps) {
        unsigned pc=cpu->gprs[15]-8;
        if(pc>=suspend_address && pc<suspend_address+128 &&
           core->busRead32(core,pc)==0xef030000) break;
        core->step(core);
    }
    menu_require(steps<30000000,"Sleep reaches BIOS Stop");
    for(unsigned i=0;i<100 && !cpu->halted;++i) core->step(core);
    fprintf(stderr,"Sleep: pc=%08x halted=%d keycnt=%04x\n",cpu->gprs[15],cpu->halted,core->busRead16(core,0x04000132));
    menu_require(cpu->halted,"Sleep halts CPU");
    core->setKeys(core,12); /* Start+Select wake gesture. */
    menu_frames(2);
    core->setKeys(core,0); menu_frames(60);
    menu_require(menu_read("main_ui_selection")==8,"Sleep wakes back to menu");
    puts("Sleep / Start+Select wake passed");
    menu_close();
    menu_open(); menu_choose(9); menu_tap(1); menu_frames(1200); /* Restart */
    unsigned before=menu_read("frametotal"); menu_frames(60);
    menu_require(menu_read("frametotal")-before>=20,"Restart resumes emulation");
    check_custom_border(core);
    puts("Restart returned to running emulation");
}
static void menu_exit_check(struct mCore *core) {
    struct ARMCore *cpu=core->cpu;unsigned steps;
    menu_open(); menu_choose(10); /* Exit: test through reset handoff only. */
    core->setKeys(core,1);
    unsigned reset=menu_symbol("XGB_VRAM");
    for(steps=0;steps<30000000;++steps) {
        unsigned pc=cpu->gprs[15]-8;
        if(pc==reset) break;
        core->step(core);
    }
    menu_require(steps<30000000,"Exit reaches copied cartridge reset routine");
    menu_require(core->busRead16(core,0x04000000)&0x80,"Exit blanks display");
    puts("Exit reached cartridge reset handoff; return to DE kernel requires hardware");
    core->setKeys(core,0);
}
