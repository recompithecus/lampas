/* input_tables.c: decodes data/input_tables.c's tables from the cartridge (convert.h) */
#include "data/input_tables.c"
#include "convert.h"

#define DEMO_SCRIPTS_BANK 0x84

#define DEMO_SCRIPTS_ADDR 0xF700

static DemoStep step_read(uint16_t at)
{
    DemoStep s = { 0 };

    s.buttons = (uint16_t)(cart8(cart_offset(DEMO_SCRIPTS_BANK, (uint16_t)(DEMO_SCRIPTS_ADDR + at))) << 8);
    s.frames = cart8(cart_offset(DEMO_SCRIPTS_BANK, (uint16_t)(DEMO_SCRIPTS_ADDR + at + 1)));
    return s;
}

void input_tables_decode(void)
{
    for (unsigned at = 0; at < DEMO_SCRIPT_BYTES; at++)
        demo_steps[at] = step_read((uint16_t)at);
}
