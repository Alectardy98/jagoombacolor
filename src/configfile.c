#include "configfile.h"
#include "game_config.h"
#include "ff.h"
#include <string.h>
#ifdef STATEFILE_EXTERNAL_FS
extern unsigned char pReadCache[];
#define file (*(FIL *)(pReadCache+512))
#define path ((char *)(pReadCache+1536))
#define temp ((char *)(pReadCache+1856))
#define backup ((char *)(pReadCache+2176))
#else
static FIL file;
static char path[320],temp[320],backup[320];
static FATFS filesystem;
#endif
static int read_file(const char *name,GameConfig *c) {
 UINT got=0;if(f_open(&file,name,FA_READ)!=FR_OK)return 0;
 int ok=f_size(&file)==sizeof(*c)&&f_read(&file,c,sizeof(*c),&got)==FR_OK&&got==sizeof(*c);
 if(f_close(&file)!=FR_OK)ok=0;
 return ok&&game_config_valid(c);
}
static int operation(const BankIO *io,const char *name,int save) {
 if(strlen(name)>246 || strchr(name,'/') || strchr(name,92))return 0;
 strcpy(path,GAME_CONFIG_FOLDER);strcat(path,name);strcat(path,".jcfg");
 strcpy(temp,path);strcat(temp,".tmp");strcpy(backup,path);strcat(backup,".bak");
 GameConfig c,old;
 if(!save) {
  memset(&c,0,sizeof(c));
  if(!read_file(path,&c) && !read_file(backup,&c))memset(&c,0,sizeof(c));
  /* Always clear an absent game's config; never inherit the previous game's. */
  return io->write(0,&c,sizeof(c));
 }
 if(!io->read(0,&c,sizeof(c)))return 0;
 if(c.magic!=GAME_CONFIG_MAGIC)return 1; /* No settings written yet. */
 if(!game_config_valid(&c))return 0;
 if(read_file(path,&old)&&!memcmp(&c,&old,sizeof(c)))return 1;
 FRESULT result=f_mkdir("/SYSTEM");if(result!=FR_OK&&result!=FR_EXIST)return 0;
 result=f_mkdir("/SYSTEM/GOOMBA COLOR EXTRAS");if(result!=FR_OK&&result!=FR_EXIST)return 0;
 result=f_mkdir("/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Config");if(result!=FR_OK&&result!=FR_EXIST)return 0;
 if(f_open(&file,temp,FA_WRITE|FA_CREATE_ALWAYS)!=FR_OK)return 0;
 UINT written=0;int ok=f_write(&file,&c,sizeof(c),&written)==FR_OK&&written==sizeof(c);
 if(ok)ok=f_sync(&file)==FR_OK;
 if(f_close(&file)!=FR_OK)ok=0;
 if(!ok||!read_file(temp,&old)||memcmp(&c,&old,sizeof(c)))return 0;
 if(f_stat(path,0)==FR_OK) {
  result=f_unlink(backup);if(result!=FR_OK&&result!=FR_NO_FILE)return 0;
  if(f_rename(path,backup)!=FR_OK)return 0;
 }
 return f_rename(temp,path)==FR_OK;
}
static int perform(const BankIO *io,const char *name,int save) {
#ifndef STATEFILE_EXTERNAL_FS
 if(f_mount(&filesystem,"",1)!=FR_OK)return 0;
#endif
 int ok=operation(io,name,save);
#ifndef STATEFILE_EXTERNAL_FS
 f_mount(0,"",0);
#endif
 return ok;
}
int configfile_export(const BankIO *io,const char *name){return perform(io,name,1);}
int configfile_prepare(const BankIO *io,const char *name){return perform(io,name,0);}
