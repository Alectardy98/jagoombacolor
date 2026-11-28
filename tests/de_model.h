/* Source-backed cartridge register model. Real flashcart timing is unverified. */
static FILE *sd_image;
static unsigned sd_mode, sd_lba, sd_command, command_kind, sd_reads, sd_writes;
static unsigned rumble_on,rumble_off;
static unsigned char sd_buffer[512];
static uint32_t (*original_load16)(struct ARMCore *,uint32_t,int *);
static uint32_t sd_load16(struct ARMCore *cpu,uint32_t address,int *cycles) {
    if(address>=0x09e00000 && address<0x09e00200 && sd_mode) {
        if(sd_mode==3) return sd_image?0:0xeee1;
        unsigned i=address-0x09e00000;
        return sd_buffer[i]|((unsigned)sd_buffer[i+1]<<8);
    }
    return original_load16(cpu,address,cycles);
}
static int sd_store(struct ARMCore *cpu,unsigned address,unsigned v,int *cycles) {
    (void)cpu;(void)cycles;
    if(sd_mode && address>=0x09e00000 && address<0x09e00200) {
        unsigned i=address-0x09e00000; sd_buffer[i]=v; sd_buffer[i+1]=v>>8; return 1;
    }
    if(address==0x08001000 && (v==0 || v==2)) {
        if(v) ++rumble_on; else ++rumble_off;
        return 1;
    }
    if(address==0x09fe0000 && v==0xd200) phase=1;
    else if(phase==1 && address==0x08000000 && v==0x1500) phase=2;
    else if(phase==2 && address==0x08020000 && v==0xd200) phase=3;
    else if(phase==3 && address==0x08040000 && v==0x1500) phase=4;
    else if(phase==4 && address==0x09c00000 && !(v&15) && v<=0x70) { pending=v>>4;command_kind=0;phase=5; }
    else if(phase==4 && address==0x09400000) { pending=v;command_kind=1;phase=5; }
    else if(phase==4 && address==0x09e20000 && v==0xf1) { command_kind=2;phase=5; }
    else if(phase==4 && address==0x09600000) { sd_lba=v;phase=6; }
    else if(phase==6 && address==0x09620000) { sd_lba|=v<<16;phase=7; }
    else if(phase==7 && address==0x09640000) { sd_command=v;command_kind=3;phase=5; }
    else if(phase==5 && address==0x09fc0000 && v==0x1500) {
        phase=0;
        if(command_kind==0) {
            memcpy(banks[active],gba->memory.savedata.data,65536);
            active=pending;memcpy(gba->memory.savedata.data,banks[active],65536);++switches;
        } else if(command_kind==1) sd_mode=pending;
        else if(command_kind==3 && sd_image) {
            if((sd_command&0x7fff)!=1 || fseek(sd_image,(long)sd_lba*512,SEEK_SET)) { ++protocol_errors;return 1; }
            if(sd_command&0x8000) { if(fwrite(sd_buffer,1,512,sd_image)!=512) ++protocol_errors;fflush(sd_image);++sd_writes; }
            else { if(fread(sd_buffer,1,512,sd_image)!=512) ++protocol_errors;++sd_reads; }
        }
    } else if(phase && address>=0x08000000) { fprintf(stderr,"Cartridge protocol phase=%u address=%08x value=%04x\n",phase,address,v);++protocol_errors;phase=0; }
    else return 0;
    return 1;
}
