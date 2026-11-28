#include "game_config.h"
#include <stddef.h>
typedef char config_size_must_be_32[sizeof(GameConfig)==32?1:-1];
static uint32_t hash(const GameConfig *c) {
 const uint8_t *p=(const uint8_t *)c;uint32_t h=2166136261u;
 for(unsigned i=0;i<offsetof(GameConfig,hash);++i)h=(h^p[i])*16777619u;
 return h;
}
void game_config_seal(GameConfig *c){c->magic=GAME_CONFIG_MAGIC;c->version=1;c->hash=hash(c);}
int game_config_valid(const GameConfig *c){
 return c->magic==GAME_CONFIG_MAGIC && c->version==1 && c->hash==hash(c) &&
 c->palette<94 && c->gamma<5 && c->sgb_palette<4 && c->vsync<3 && c->fps<2 &&
 c->sleep<4 && c->autoload<2 && c->gb_type<4 && c->auto_border<2 && c->gba_mode<2 &&
 c->timer>=1 && c->timer<=2 && c->lcd<4 && c->custom_border_off<2;
}
