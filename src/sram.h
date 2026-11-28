#ifndef __SRAM_H__
#define __SRAM_H__
/* Older raw Goomba records are imported, but compressed records are ignored. */
typedef struct {
    u16 size, type;
    u32 uncompressed_size, framecount, checksum;
    char title[32];
} stateheader;
typedef struct {
    u16 size, type;
    char unused1, palettebank, misc, reserved3;
    u32 sram_checksum, zero;
    char reserved4[32];
} configdata;
extern u32 sram_owner;
extern u32 raw_save_error;
void bytecopy(u8 *dst, u8 *src, int count);
u32 checksum_this(void);
int using_flashcart(void);
int backup_gb_sram(int called_from);
int get_saved_sram(void);
void raw_save_frame(void);
void raw_select_bank(unsigned bank);
void raw_before_loadcart(void);
void readconfig(void);
void writeconfig(void);
void quicksave(void);
void quickload(void);
void savestatemenu(void);
void loadstatemenu(void);
void managesram(void);
static __inline u32 get_sram_owner(void) { return sram_owner; }
#endif
