#include "bankstore.h"
#include <stddef.h>
#define MAGIC 0x3253474au
#define HASH_SEED 2166136261u
#ifdef __arm__
#define SCRATCH __attribute__((section(".sbss")))
#else
#define SCRATCH
#endif
/* Operations are synchronous and non-reentrant; keep scratch off the GBA stack. */
#ifdef STATEFILE_EXTERNAL_FS
extern unsigned char pReadCache[];
#define block ((uint8_t (*)[256])(pReadCache+4096))[0]
#else
static SCRATCH uint8_t block[256];
#endif
uint32_t bank_hash(uint32_t hash, const void *data, uint32_t size) {
    const uint8_t *p = data;
    while (size--) hash = (hash ^ *p++) * 16777619u;
    return hash;
}
static int valid(const BankIO *io, BankHeader *h) {
    if (!io->read(0, h, sizeof(*h))) return 0;
    return h->magic == MAGIC && h->version == 1 && h->state_size > 0 &&
        h->state_size <= BANKSTORE_STATE_MAX && !(h->state_size & 3) &&
        h->ram_size <= BANKSTORE_RAM_MAX && !(h->ram_size & 3) &&
        h->header_hash == bank_hash(HASH_SEED, h, offsetof(BankHeader, header_hash));
}
static int payload_valid(const BankIO *io, const BankHeader *h) {
    uint32_t hash = HASH_SEED, offset = sizeof(*h);
    uint32_t remaining = h->state_size + h->ram_size;
    while (remaining) {
        uint32_t n = remaining < sizeof(block) ? remaining : sizeof(block);
        if (!io->read(offset, block, n)) return 0;
        hash = bank_hash(hash, block, n);
        offset += n; remaining -= n;
    }
    return hash == h->payload_hash;
}
int bank_validate(const BankIO *io, BankHeader *header) {
    return valid(io, header) && payload_valid(io, header);
}
int bank_save(const BankIO *io, const BankIO *ram, uint32_t game, uint32_t frames,
              const void *state, uint32_t state_size, uint32_t ram_size) {
    if (!state_size || state_size > BANKSTORE_STATE_MAX || (state_size & 3) ||
        ram_size > BANKSTORE_RAM_MAX || (ram_size & 3)) return 0;
    BankHeader h = {MAGIC, 1, game, frames, state_size, ram_size, 0, 0};
    uint32_t invalid = 0;
    if (!io->write(0, &invalid, 4) || !io->write(sizeof(h), state, state_size)) return 0;
    h.payload_hash = bank_hash(HASH_SEED, state, state_size);
    for (uint32_t offset = 0; offset < ram_size;) {
        uint32_t n = ram_size - offset;
        if (n > sizeof(block)) n = sizeof(block);
        if (!ram->read(offset, block, n) || !io->write(sizeof(h) + state_size + offset, block, n))
            return 0;
        h.payload_hash = bank_hash(h.payload_hash, block, n);
        offset += n;
    }
    h.header_hash = bank_hash(HASH_SEED, &h, offsetof(BankHeader, header_hash));
    /* An interrupted write leaves an invalid slot, never a loadable partial image. */
    if (!payload_valid(io, &h) || !io->write(4, (const uint8_t *)&h + 4, sizeof(h) - 4) ||
        !io->write(0, &h.magic, 4)) return 0;
    return valid(io, &h);
}
int bank_load(const BankIO *io, const BankIO *ram, uint32_t game,
              void *state, uint32_t expected_ram_size, BankHeader *h) {
    if (!valid(io, h) || h->game != game || h->ram_size != expected_ram_size ||
        !payload_valid(io, h)) return 0;
    if (!io->read(sizeof(*h), state, h->state_size)) return 0;
    for (uint32_t offset = 0; offset < h->ram_size;) {
        uint32_t n = h->ram_size - offset;
        if (n > sizeof(block)) n = sizeof(block);
        if (!io->read(sizeof(*h) + h->state_size + offset, block, n) ||
            !ram->write(offset, block, n)) return 0;
        offset += n;
    }
    return 1;
}
