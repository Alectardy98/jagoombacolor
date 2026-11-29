#include "statebridge.h"
#include "statefile.h"
#include "configfile.h"
#include <stddef.h>
#include <string.h>
#define META_MAGIC 0x3642474au
#define STATE_MAGIC 0x3253474au
#define SEED 2166136261u
typedef struct { uint32_t magic,version; char title[256]; uint32_t hash; } Context;
typedef char context_size_check[sizeof(Context)==STATEBRIDGE_META_SIZE?1:-1];
int statebridge_is_gb_file(const char *filename) {
    const char *ext=strrchr(filename,'.');
    if(!ext || (ext[1]!='g' && ext[1]!='G') || (ext[2]!='b' && ext[2]!='B')) return 0;
    return ext[3]==0 || ((ext[3]=='c' || ext[3]=='C') && ext[4]==0);
}
static int context_valid(const Context *c) {
    return c->magic==META_MAGIC && (c->version==2||c->version==0x202||c->version==0x302) && c->title[255]==0 &&
        c->hash==bank_hash(SEED,c,offsetof(Context,hash)) && statebridge_is_gb_file(c->title);
}
int statebridge_export(const BankIO *state,const BankIO *metadata,const BankIO *config) {
    Context c;BankHeader h;
    if(!metadata->read(0,&c,sizeof(c))) return 0;
    if(!context_valid(&c)) return 1; /* No filename-based GB/GBC launch context. */
    if(config && !configfile_export(config,c.title)) return 0;
    if(!state->read(0,&h,sizeof(h))) return 0;
    if(h.magic!=STATE_MAGIC) return 1;
    if(!bank_validate(state,&h)) return 0;
    return statefile_save_user(state,c.title,c.version==2?1:c.version>>8);
}
int statebridge_prepare_user(const BankIO *state,const BankIO *metadata,const BankIO *config,const char *title,unsigned user) {
    if(user<1||user>3)return 0;
    if(!statebridge_is_gb_file(title)) return 1;
    /* Reserve FAT's 255-character component limit for .jst.tmp/.jst.bak. */
    if(strlen(title)>(config?246:247) || strchr(title,'/') || strchr(title,'\\')) return 0;
    if(!statebridge_export(state,metadata,config)) return 0;
    uint32_t zero=0;
    if(!state->write(0,&zero,4) || !metadata->write(0,&zero,4)) return 0;
    Context c={META_MAGIC,user==1?2:2|(user<<8),{0},0};
    strcpy(c.title,title);
    c.hash=bank_hash(SEED,&c,offsetof(Context,hash));
    if(!metadata->write(4,(const uint8_t *)&c+4,sizeof(c)-4) || !metadata->write(0,&c.magic,4)) return 0;
    Context check;
    if(!metadata->read(0,&check,sizeof(check)) || !context_valid(&check) ||
       memcmp(&check,&c,sizeof(c))) return 0;
    if(config && !configfile_prepare(config,c.title)) return 0;
    statefile_load_user(state,c.title,user);
    return 1;
}

int statebridge_prepare(const BankIO *s,const BankIO *m,const BankIO *c,const char *title){return statebridge_prepare_user(s,m,c,title,1);}
