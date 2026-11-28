#include "custom_border_format.h"
/* Marc Robledo/MiSTer .sgb: 8192 SNES tile bytes, 1792 map bytes,
 * then 128 palette bytes. No header, compression or ROM modification. */
int custom_border_valid(const volatile uint8_t *p,uint32_t n) {
    if(n!=CUSTOM_BORDER_SIZE) return 0;
    for(unsigned i=0x2000;i<0x2700;i+=2)
        if(p[i+1]&3) return 0; /* Only 256 tiles are present. */
    return 1;
}
uint32_t custom_border_hash(const volatile uint8_t *p) {
    uint32_t hash=2166136261u;
    for(unsigned i=0;i<CUSTOM_BORDER_SIZE;++i) hash=(hash^p[i])*16777619u;
    return hash;
}
void custom_border_decode(const volatile uint8_t *p,volatile uint32_t *tiles,volatile uint16_t *map,volatile uint16_t *palette) {
    for(unsigned t=0;t<256;++t) for(unsigned y=0;y<8;++y) {
        const volatile uint8_t *row=p+t*32+y*2;
        uint32_t pixels=0;
        for(unsigned x=0;x<8;++x) {
            unsigned bit=7-x;
            unsigned color=((row[0]>>bit)&1)|(((row[1]>>bit)&1)<<1)|
                (((row[16]>>bit)&1)<<2)|(((row[17]>>bit)&1)<<3);
            pixels|=color<<(x*4);
        }
        tiles[t*8+y]=pixels;
    }
    for(unsigned i=0;i<32*28;++i) {
        unsigned v=p[0x2000+i*2]|(p[0x2001+i*2]<<8);
        map[i]=((v&255)+16)|(((v>>14)&3)<<10)|((((v>>10)&3)+1)<<12);
    }
    for(unsigned i=0;i<64;++i) palette[i]=(p[0x2700+i*2]|(p[0x2701+i*2]<<8))&0x7fff;
}
