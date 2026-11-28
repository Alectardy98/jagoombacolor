#ifndef BANKSTORE_H
#define BANKSTORE_H
#include <stdint.h>
/* Four 64 KiB physical windows; one raw state including up to 128 KiB RAM. */
#define BANKSTORE_CAPACITY 0x40000u
#define BANKSTORE_STATE_MAX 0x10000u
#define BANKSTORE_RAM_MAX 0x20000u
typedef struct {
    int (*read)(uint32_t offset, void *data, uint32_t size);
    int (*write)(uint32_t offset, const void *data, uint32_t size);
} BankIO;
typedef struct {
    uint32_t magic, version, game, frames;
    uint32_t state_size, ram_size, payload_hash, header_hash;
} BankHeader;
uint32_t bank_hash(uint32_t hash, const void *data, uint32_t size);
int bank_validate(const BankIO *io, BankHeader *header);
int bank_save(const BankIO *io, const BankIO *ram, uint32_t game, uint32_t frames,
              const void *state, uint32_t state_size, uint32_t ram_size);
int bank_load(const BankIO *io, const BankIO *ram, uint32_t game,
              void *state, uint32_t expected_ram_size, BankHeader *header);
#endif
