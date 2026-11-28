#ifndef CUSTOM_BORDER_FORMAT_H
#define CUSTOM_BORDER_FORMAT_H
#include <stdint.h>
#define CUSTOM_BORDER_SIZE 0x2780u
#define CUSTOM_BORDER_MAGIC0 0x4442474au
#define CUSTOM_BORDER_MAGIC1 0x30313052u
#define CUSTOM_BORDER_FOLDER "/SYSTEM/GOOMBA COLOR EXTRAS/SGB Borders/"
typedef struct { uint32_t magic0,magic1,size,hash; uint8_t data[CUSTOM_BORDER_SIZE]; } CustomBorderSlot;
int custom_border_valid(const volatile uint8_t *data,uint32_t size);
uint32_t custom_border_hash(const volatile uint8_t *data);
void custom_border_decode(const volatile uint8_t *data,volatile uint32_t *tiles,volatile uint16_t *map,volatile uint16_t *palette);
#endif
