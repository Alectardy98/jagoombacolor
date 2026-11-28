#ifndef GAME_CONFIG_H
#define GAME_CONFIG_H
#include <stdint.h>
#define GAME_CONFIG_MAGIC 0x4746434au
#define GAME_CONFIG_FOLDER "/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Config/"
/* Exactly 32 bytes. This record lives at FRAM page 20, offset 0. */
typedef struct {
 uint32_t magic,version,joycfg;
 uint8_t palette,gamma,sgb_palette,vsync,fps,sleep,autoload,gb_type;
 uint8_t auto_border,gba_mode,timer,lcd,custom_border_off,reserved[3];
 uint32_t hash;
} GameConfig;
int game_config_valid(const GameConfig *c);
void game_config_seal(GameConfig *c);
#endif
