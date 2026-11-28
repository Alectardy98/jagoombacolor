#include "includes.h"
#include "bankstore.h"

/* Source reference: omega-de-kernel/Ezcard_OP.c SetRampage and gba_rts_patch.s.
 * 00/10: game save; 20/30: native RTS video scratch; 40..70: native RTS WRAM.
 * Jagoomba uses 40..70 for ONE raw state. Kernel RTS use can overwrite it.
 * This source-backed mapping still needs physical DE/overclock verification.
 */
EWRAM_DATA u32 save_start = 0xE000; /* Retained for upstream CPU reset code. */
EWRAM_BSS u32 sram_owner;
EWRAM_BSS u32 raw_save_error;
EWRAM_BSS u32 raw_ram_size;
static EWRAM_BSS u32 game_key, group, cursor;
static EWRAM_BSS int ready, storage_ready, active_page;
static EWRAM_BSS stateheader old_header;
extern int SaveState(u8 *dest);
extern int LoadState(u8 *source, int length);
extern u32 frametotal;

/* Keep the unlock sequence out of ROM, as in the reference kernel. */
static void __attribute__((section(".iwram"), noinline)) set_page(unsigned page) {
    *(vu16 *)0x09fe0000 = 0xd200;
    *(vu16 *)0x08000000 = 0x1500;
    *(vu16 *)0x08020000 = 0xd200;
    *(vu16 *)0x08040000 = 0x1500;
    *(vu16 *)0x09c00000 = page;
    *(vu16 *)0x09fc0000 = 0x1500;
}
static void select_page(unsigned page) {
    if (active_page != (int)page) { set_page(page); active_page = page; }
}
/* All callers restore window 0 before resuming emulation/interrupts. */
static int transfer(unsigned first_page, uint32_t capacity, uint32_t offset,
                    void *data, uint32_t size, int write) {
    if (offset > capacity || size > capacity - offset) return 0;
    u8 *bytes = data;
    while (size) {
        unsigned within = offset & 0xffff;
        unsigned n = 0x10000 - within;
        if (n > size) n = size;
        /* Gameplay must keep servicing display/audio interrupts. Only the
         * short bank-window transaction is atomic, never a whole RAM scan. */
        if (n > 32) n = 32;
        u16 ime = REG_IME; REG_IME = 0;
        select_page(first_page + ((offset >> 16) << 4));
        vu8 *window = (vu8 *)MEM_SRAM + within;
        for (unsigned i = 0; i < n; ++i) {
            if (write) {
                int attempt;
                for (attempt = 0; attempt < 3; ++attempt) {
                    window[i] = bytes[i];
                    if (window[i] == bytes[i]) break;
                }
                if (attempt == 3) {
                    raw_save_error = 1;
                    select_page(0); REG_IME = ime;
                    return 0;
                }
            } else {
                u8 value = window[i];
                int attempt;
                for (attempt = 0; attempt < 3; ++attempt) {
                    u8 again = window[i];
                    if (value == again) break;
                    value = again;
                }
                if (attempt == 3) {
                    raw_save_error = 1;
                    select_page(0); REG_IME = ime;
                    return 0;
                }
                bytes[i] = value;
            }
        }
        select_page(0); REG_IME = ime;
        offset += n; bytes += n; size -= n;
    }
    return 1;
}
static int ram_read(uint32_t p, void *d, uint32_t n) { return transfer(0, 0x20000, p, d, n, 0); }
static int ram_write(uint32_t p, const void *d, uint32_t n) { return transfer(0, 0x20000, p, (void *)d, n, 1); }
static int state_read(uint32_t p, void *d, uint32_t n) { return transfer(0x40, BANKSTORE_CAPACITY, p, d, n, 0); }
static int state_write(uint32_t p, const void *d, uint32_t n) { return transfer(0x40, BANKSTORE_CAPACITY, p, (void *)d, n, 1); }
static const BankIO ram_io = {ram_read, ram_write}, state_io = {state_read, state_write};
static u8 *shadow(void) { return ewram_start + 0x10000; }
static unsigned group_size(void) {
    unsigned left = raw_ram_size - group * 0x8000;
    return left < 0x8000 ? left : 0x8000;
}
int using_flashcart(void) { return ((u32)textstart & 0x08000000) != 0; }

u32 checksum_this(void) {
    u32 sum = 0;
    for (unsigned i = 0; i < 0x4000; i += 128)
        sum += romstart[i] | ((u32)romstart[i+1] << 8) |
               ((u32)romstart[i+2] << 16) | ((u32)romstart[i+3] << 24);
    return sum;
}
static unsigned game_ram_size(void) {
    if (!(g_cartflags & 2)) return 0;
    if (romstart[0x147] == 5 || romstart[0x147] == 6) return 512;
    static const u32 sizes[] = {0, 2048, 8192, 32768, 131072, 65536};
    unsigned code = romstart[0x149];
    if (code >= ARRSIZE(sizes)) { raw_save_error = 2; return 0; }
    return sizes[code];
}
/* Prepare flat raw bytes only when needed; no compression or save headers. */
static int ensure_storage(void) {
    if (storage_ready) return 1;
    u8 zero = 0;
    for (u32 i = 0; i < raw_ram_size; ++i)
        if (!ram_write(i, &zero, 1)) return 0;
    if (!ram_write(group * 0x8000, XGB_SRAM, group_size())) return 0;
    storage_ready = 1;
    memcpy(shadow(), XGB_SRAM, group_size());
    return 1;
}
static int flush_range(unsigned start, unsigned count) {
    u8 *previous = shadow();
    for (unsigned i = start; i < start + count;) {
        if (previous[i] == XGB_SRAM[i]) { ++i; continue; }
        if (!ensure_storage()) return 0;
        unsigned end = i + 1;
        while (end < start + count && end - i < 32 &&
               previous[end] != XGB_SRAM[end]) ++end;
        if (!ram_write(group * 0x8000 + i, XGB_SRAM + i, end - i)) return 0;
        memcpy(previous + i, XGB_SRAM + i, end - i);
        i = end;
    }
    return 1;
}
int backup_gb_sram(int called_from) {
    (void)called_from;
    if (!ready || !raw_ram_size) return 1;
    /* transfer() protects each bank transaction. Leave display/audio IRQs
     * enabled while scanning, including configuration writes on menu exit. */
    return flush_range(0, group_size());
}
void raw_before_loadcart(void) {
    if (ready) de_rumble_stop();
    backup_gb_sram(0);
    ready = 0;
}
void raw_save_frame(void) {
    if (!ready || !raw_ram_size) return;
    unsigned size = group_size(), count = size - cursor;
    if (count > 1024) count = 1024;
    if (flush_range(cursor, count)) cursor = (cursor + count) % size;
}
void raw_select_bank(unsigned bank) {
    if (!ready || raw_ram_size <= 0x8000) return;
    unsigned next = ((bank * 0x2000) & (raw_ram_size - 1)) >> 15;
    if (next == group) return;
    u16 ime = REG_IME; REG_IME = 0;
    if (flush_range(0, group_size())) {
        group = next; cursor = 0;
        if (storage_ready) ram_read(group * 0x8000, XGB_SRAM, group_size());
        else memset(XGB_SRAM, 0, group_size());
        if (raw_save_error) ready = 0;
        memcpy(shadow(), XGB_SRAM, group_size());
    }
    if (raw_save_error) ready = 0;
    select_page(0); REG_IME = ime;
}
int get_saved_sram(void) {
    ready = 0; raw_save_error = 0; group = cursor = 0;
    raw_ram_size = game_ram_size();
    sram_owner = checksum_this();
    /* Stronger state identity than the legacy battery-record checksum. */
    game_key = bank_hash(2166136261u, romstart, 0x4000);
    if (!using_flashcart() || !raw_ram_size) { ready = 1; return 0; }
    u16 ime = REG_IME; REG_IME = 0;
    active_page = -1; select_page(0);
    u32 magic = 0;
    ram_read(0, &magic, 4);
    storage_ready = magic != 0x57a731d8 && magic != 0x57a731d9;
    memset(XGB_SRAM, 0, 0x8000);
    if (storage_ready) {
        ram_read(0, XGB_SRAM, group_size());
    } else {
        /* Legacy raw record import only. Compressed records are simply skipped. */
        for (unsigned p = 4; p + sizeof(old_header) <= 0xE000;) {
            if (!ram_read(p, &old_header, sizeof(old_header))) break;
            if (old_header.size < sizeof(old_header) || old_header.size > 0xE000 - p) break;
            if (old_header.type == 1 && old_header.checksum == sram_owner &&
                old_header.uncompressed_size == raw_ram_size &&
                old_header.size == sizeof(old_header) + raw_ram_size) {
                ram_read(p + sizeof(old_header), XGB_SRAM, raw_ram_size);
                break;
            }
            p += old_header.size;
        }
    }
    memcpy(shadow(), XGB_SRAM, group_size());
    select_page(0); REG_IME = ime; ready = raw_save_error == 0;
    return ready;
}
/* Small saves have unused padding in the kernel's 64 KiB file. Large saves
 * use a keyed record in the native RTS scratch area instead. No compression. */
typedef struct {
    u32 magic, key;
    u8 palette, misc;
    u16 reserved;
    u32 hash;
} RawConfig;
static unsigned config_page(const u8 *rom) {
    return rom[0x149] == 4 || rom[0x149] == 5 ? 0x20 : 0;
}
void readconfig(void) {
    if (!using_flashcart()) return;
    u8 *rom = findrom2(0);
    RawConfig cfg;
    u16 ime = REG_IME; REG_IME = 0;
    int ok = transfer(config_page(rom), 0x10000, 0xffe0, &cfg, sizeof(cfg), 0);
    select_page(0); REG_IME = ime;
    if (!ok || cfg.magic != 0x3143464a || cfg.key != bank_hash(2166136261u, rom, 0x4000) ||
        cfg.hash != bank_hash(2166136261u, &cfg, 12)) return;
    palettebank = cfg.palette;
    stime = cfg.misc & 3;
    request_gb_type = (cfg.misc >> 2) & 3;
    autostate = (cfg.misc >> 4) & 1;
    gammavalue = cfg.misc >> 5;
}
void writeconfig(void) {
    if (!ready || !using_flashcart() || !backup_gb_sram(1)) return;
    RawConfig cfg = {0x3143464a, game_key, palettebank,
        (stime & 3) | ((request_gb_type & 3) << 2) | ((autostate & 1) << 4) |
        ((gammavalue & 7) << 5), 0, 0};
    cfg.hash = bank_hash(2166136261u, &cfg, 12);
    u16 ime = REG_IME; REG_IME = 0;
    transfer(config_page(romstart), 0x10000, 0xffe0, &cfg, sizeof(cfg), 1);
    select_page(0); REG_IME = ime;
}
static void message(char *text) {
    make_ui_visible(); drawtext(9, text, 0);
    for (int i = 0; i < 60; ++i) waitframe();
}
void quicksave(void) {
    if (!ready || !using_flashcart()) return;
    u16 ime = REG_IME; REG_IME = 0;
    int ok = backup_gb_sram(1);
    if (raw_ram_size && !storage_ready) ok = ok && ensure_storage();
    int size = SaveState(ewram_start);
    if (size <= 0 || size > BANKSTORE_STATE_MAX) ok = 0;
    if (ok) ok = bank_save(&state_io, &ram_io, game_key, frametotal,
                           ewram_start, size, raw_ram_size);
    select_page(0); REG_IME = ime;
    if (!ok) message("State FRAM write failed");
}
void quickload(void) {
    if (!ready || !using_flashcart()) return;
    BankHeader header;
    u16 ime = REG_IME; REG_IME = 0;
    int ok = bank_load(&state_io, &ram_io, game_key, ewram_start, raw_ram_size, &header);
    if (ok) {
        ready = 0; /* Mapper restoration must not flush the pre-load cache. */
        ok = LoadState(ewram_start, header.state_size) == 0;
        group = ((g_banks[2] * 0x2000u) & (raw_ram_size ? raw_ram_size - 1 : 0)) >> 15;
        if (raw_ram_size) ram_read(group * 0x8000, XGB_SRAM, group_size());
        memcpy(shadow(), XGB_SRAM, raw_ram_size ? group_size() : 0);
        storage_ready = 1; cursor = 0; ready = 1;
        frametotal = header.frames;
    }
    select_page(0); REG_IME = ime;
    if (!ok) {
        if (raw_save_error) ready = 0;
        message("No valid raw state");
    }
}
void savestatemenu(void) { quicksave(); }
void loadstatemenu(void) { quickload(); }
void managesram(void) {
    message(raw_save_error ? "Save I/O failed" : "Raw saving is automatic");
}
