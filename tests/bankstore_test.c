#include "bankstore.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char storage[BANKSTORE_CAPACITY], battery[BANKSTORE_RAM_MAX];
static unsigned char state[BANKSTORE_STATE_MAX], restored[BANKSTORE_STATE_MAX];
static unsigned char original[BANKSTORE_RAM_MAX];
static int fail_after = -1, bytes_written, ram_writes;
static int rd(uint32_t p, void *d, uint32_t n) {
    if (p > sizeof(storage) || n > sizeof(storage)-p) return 0;
    memcpy(d,storage+p,n); return 1;
}
static int wr(uint32_t p, const void *d, uint32_t n) {
    if (p > sizeof(storage) || n > sizeof(storage)-p) return 0;
    if (fail_after >= 0 && bytes_written + (int)n > fail_after) {
        int partial = fail_after - bytes_written;
        if (partial > 0) memcpy(storage+p,d,partial);
        bytes_written = fail_after; return 0;
    }
    memcpy(storage+p,d,n); bytes_written += n; return 1;
}
static int rr(uint32_t p, void *d, uint32_t n) {
    if (p > sizeof(battery) || n > sizeof(battery)-p) return 0;
    memcpy(d,battery+p,n); return 1;
}
static int rw(uint32_t p, const void *d, uint32_t n) {
    if (p > sizeof(battery) || n > sizeof(battery)-p) return 0;
    memcpy(battery+p,d,n); ++ram_writes; return 1;
}
int main(void) {
    BankIO io={rd,wr}, ram={rr,rw}; BankHeader h;
    uint32_t rng=0x12345678;
    for(unsigned i=0;i<sizeof(original);i++){
        rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;
        original[i]=(unsigned char)rng;
    }
    memcpy(state,original,sizeof(state));
    const unsigned sizes[]={0,512,2048,8192,32768,65536,131072};
    for(unsigned i=0;i<sizeof(sizes)/sizeof(*sizes);i++) {
        unsigned size=sizes[i];
        memcpy(battery,original,sizeof(battery));
        memset(storage,0,sizeof(storage));
        assert(bank_save(&io,&ram,123,456,state,sizeof(state),size));
        memset(battery,0,sizeof(battery));
        assert(bank_load(&io,&ram,123,restored,size,&h));
        assert(!memcmp(state,restored,sizeof(state)) && !memcmp(battery,original,size));
        ram_writes=0;
        assert(!bank_load(&io,&ram,124,restored,size,&h) && !ram_writes);
        assert(!bank_load(&io,&ram,123,restored,size^512,&h) && !ram_writes);
        storage[sizeof(BankHeader)+65535]^=1;
        assert(!bank_load(&io,&ram,123,restored,size,&h) && !ram_writes);
    }
    const int failures[]={0,2,4,65535,65536,131071,196612,196638};
    for(unsigned i=0;i<sizeof(failures)/sizeof(*failures);i++) {
        fail_after=-1; bytes_written=0;
        assert(bank_save(&io,&ram,123,456,state,sizeof(state),sizeof(battery)));
        fail_after=failures[i]; bytes_written=0;
        assert(!bank_save(&io,&ram,123,457,state,sizeof(state),sizeof(battery)));
        ram_writes=0;
        int loaded=bank_load(&io,&ram,123,restored,sizeof(battery),&h);
        /* If invalidation itself never reached the device, the old image remains valid. */
        if(loaded) assert(h.frames==456); else assert(!ram_writes);
    }
    fail_after=-1;
    assert(!bank_save(&io,&ram,123,0,state,sizeof(state)+4,0));
    assert(!bank_save(&io,&ram,123,0,state,sizeof(state),sizeof(battery)+4));
    puts("Bankstore: all sizes, wrong-game/size, corruption, interrupted writes, and bounds passed.");
}
