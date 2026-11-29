#include "statefile.h"
#include "ff.h"
#include <string.h>
#ifdef __arm__
#define RAM __attribute__((section(".sbss")))
#ifndef STATEFILE_EXTERNAL_FS
extern int sd_stack_call(int (*fn)(void *),void *context);
#else
static int sd_stack_call(int (*fn)(void *),void *context) { return fn(context); }
#endif
#else
#define RAM
static int sd_stack_call(int (*fn)(void *),void *context) { return fn(context); }
#endif
#ifndef STATEFILE_EXTERNAL_FS
static RAM FATFS filesystem;
#endif
typedef struct { const BankIO *storage; const char *title; int save; unsigned user; } Request;
#ifdef STATEFILE_EXTERNAL_FS
/* Bridge calls run while the kernel transfer cache is idle (before launch or
 * during startup). Reuse it rather than adding to the kernel's crowded EWRAM. */
extern unsigned char pReadCache[];
#define block ((unsigned char (*)[512])(pReadCache))[0]
#define file (*(FIL *)(pReadCache+512))
#define path ((char *)(pReadCache+1536))
#define temporary ((char *)(pReadCache+1856))
#define backup ((char *)(pReadCache+2176))
#define request (*(Request *)(pReadCache+2496))
typedef char file_fits_transfer_cache[sizeof(FIL)<=1024?1:-1];
#else
static RAM FIL file;
static RAM unsigned char block[512];
static RAM char path[320], temporary[320], backup[320];
static RAM Request request;
#endif
static int file_read(uint32_t offset,void *data,uint32_t size) {
    UINT got;
    return f_lseek(&file,offset)==FR_OK && f_read(&file,data,size,&got)==FR_OK && got==size;
}
static const BankIO file_io={file_read,0};
static int checked_file(BankHeader *header) {
    return bank_validate(&file_io,header) &&
        f_size(&file)==sizeof(*header)+header->state_size+header->ram_size;
}
static const char *state_folder(void) {
    static const char *const folders[]={"/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Save States/","/SYSTEM/SAVER2/Goomba Color Save States/","/SYSTEM/SAVER3/Goomba Color Save States/"};
    return folders[request.user-1];
}
static int make_path(void) {
    const char *title=request.title;
    if(strlen(title)>247 || strchr(title,'/') || strchr(title,'\\')) return 0;
    strcpy(path,state_folder());
    strcat(path,title); strcat(path,".jst");
    strcpy(temporary,path); strcat(temporary,".tmp");
    strcpy(backup,path); strcat(backup,".bak");
    return 1;
}
static int save_file(void) {
    BankHeader header;
    const BankIO *io=request.storage;
    if(!bank_validate(io,&header)) return 0;
    BankHeader existing;
    if(f_open(&file,path,FA_READ)==FR_OK) {
        int same=checked_file(&existing) && !memcmp(&existing,&header,sizeof(header));
        f_close(&file);
        if(same) return 1;
    }
    FRESULT r=f_mkdir("/SYSTEM");
    if(r!=FR_OK && r!=FR_EXIST) return 0;
    r=f_mkdir(request.user==1?"/SYSTEM/GOOMBA COLOR EXTRAS":request.user==2?"/SYSTEM/SAVER2":"/SYSTEM/SAVER3");
    if(r!=FR_OK && r!=FR_EXIST) return 0;
    r=f_mkdir(state_folder());
    if(r!=FR_OK && r!=FR_EXIST) return 0;
    if(f_open(&file,temporary,FA_WRITE|FA_CREATE_ALWAYS)!=FR_OK) return 0;
    uint32_t length=sizeof(header)+header.state_size+header.ram_size;
    int ok=1;
    for(uint32_t offset=0;offset<length && ok;) {
        UINT n=length-offset, written=0;
        if(n>sizeof(block)) n=sizeof(block);
        ok=io->read(offset,block,n) && f_write(&file,block,n,&written)==FR_OK && written==n;
        offset+=n;
    }
    if(ok) ok=f_sync(&file)==FR_OK;
    if(f_close(&file)!=FR_OK) ok=0;
    if(!ok) return 0;
    if(f_open(&file,temporary,FA_READ)!=FR_OK) return 0;
    ok=checked_file(&header);
    if(f_close(&file)!=FR_OK) ok=0;
    if(!ok) return 0;
    /* Keep the preceding committed state as .bak. A failed publish can recover
     * it; filesystem metadata itself is not power-loss transactional. */
    if(f_stat(path,0)==FR_OK) {
        r=f_unlink(backup);
        if(r!=FR_OK && r!=FR_NO_FILE) return 0;
        if(f_rename(path,backup)!=FR_OK) return 0;
    }
    return f_rename(temporary,path)==FR_OK;
}
static int load_file(void) {
    BankHeader header;
    int ok=0;
    const char *names[]={path,backup};
    for(unsigned i=0;i<2;++i) {
        if(f_open(&file,names[i],FA_READ)!=FR_OK) continue;
        if(checked_file(&header)) { ok=1; break; }
        f_close(&file);
    }
    if(!ok) return 0;
    const BankIO *io=request.storage;
    uint32_t invalid=0, length=sizeof(header)+header.state_size+header.ram_size;
    ok=io->write(0,&invalid,4);
    for(uint32_t offset=sizeof(header);offset<length && ok;) {
        UINT n=length-offset;
        if(n>sizeof(block)) n=sizeof(block);
        ok=file_read(offset,block,n) && io->write(offset,block,n);
        offset+=n;
    }
    if(f_close(&file)!=FR_OK) ok=0;
    if(ok) ok=io->write(4,(const uint8_t *)&header+4,sizeof(header)-4) && io->write(0,&header.magic,4);
    return ok;
}
static int operation(void *unused) {
    (void)unused;
    if(!make_path()) return 0;
#ifndef STATEFILE_EXTERNAL_FS
    if(f_mount(&filesystem,"",1)!=FR_OK) { f_mount(0,"",0); return 0; }
#endif
    int ok=request.save?save_file():load_file();
#ifndef STATEFILE_EXTERNAL_FS
    f_mount(0,"",0);
#endif
    return ok;
}
static int perform(const BankIO *io,const char *title,int save,unsigned user) {
    if(user<1||user>3)return 0;
    request.user=user;
    request.storage=io; request.title=title; request.save=save;
    return sd_stack_call(operation,0);
}
int statefile_save(const BankIO *io,const char *title) { return perform(io,title,1,1); }
int statefile_load(const BankIO *io,const char *title) { return perform(io,title,0,1); }

int statefile_save_user(const BankIO *io,const char *title,unsigned user){return perform(io,title,1,user);}
int statefile_load_user(const BankIO *io,const char *title,unsigned user){return perform(io,title,0,user);}
