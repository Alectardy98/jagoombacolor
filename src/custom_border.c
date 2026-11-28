#include "includes.h"
#include "custom_border_format.h"
#include "custom_border.h"
/* The kernel patches this reserved ROM slot before launch. It does not use
 * save FRAM or add a second SD driver to the running emulator. */
const volatile CustomBorderSlot custom_border_slot __attribute__((section(".rodata.custom_border"),aligned(4)))={
    CUSTOM_BORDER_MAGIC0,CUSTOM_BORDER_MAGIC1,0,0,{0}
};
EWRAM_BSS unsigned custom_border_enabled;
EWRAM_BSS unsigned custom_border_disabled;
void custom_border_init(void) {
    custom_border_enabled=!custom_border_disabled && custom_border_slot.magic0==CUSTOM_BORDER_MAGIC0 &&
        custom_border_slot.magic1==CUSTOM_BORDER_MAGIC1 &&
        custom_border_valid(custom_border_slot.data,custom_border_slot.size) &&
        custom_border_hash(custom_border_slot.data)==custom_border_slot.hash;
}
void custom_border_apply(void) {
    if(!custom_border_enabled) return;
    custom_border_decode(custom_border_slot.data,(volatile uint32_t *)0x0600c200,
        (volatile uint16_t *)0x0600e800,(volatile uint16_t *)0x0600ef80);
    g_update_border_palette=1;
    ui_border_visible|=2;
    move_ui();
}

void custom_border_toggle(void) {
    unsigned was_enabled=custom_border_enabled;
    custom_border_disabled=!custom_border_disabled;
    custom_border_init();
    if(custom_border_enabled) custom_border_apply();
    else if(was_enabled) {
        /* Hide the custom layer immediately, without restarting the game.
         * A native border can be uploaded normally after this, or on restart. */
        ui_border_visible&=~2;
        move_ui();
    }
}
