/* system_tables.c: decodes data/system_tables.c's tables from the cartridge (convert.h) */
#include "data/system_tables.c"
#include "convert.h"

#define LEVEL_BANK 0x80

#define LEVEL_SET_A_ADDR 0xB7D8

#define LEVEL_SET_B_ADDR 0xB7F5

#define LEVEL_STARTS_ADDR 0xED9D

#define LEVEL_CAMERAS_ADDR 0xEF15

#define FACING_LEFT 0x8000u

static uint16_t bank_word(uint16_t addr)
{
    return cart16(cart_offset(LEVEL_BANK, addr));
}

static LevelStart start_read(uint8_t level, uint8_t restart)
{
    uint16_t at = (uint16_t)(bank_word((uint16_t)(LEVEL_STARTS_ADDR + 2 * level)) + 4 * restart);
    uint16_t camera = (uint16_t)(bank_word((uint16_t)(LEVEL_CAMERAS_ADDR + 2 * level)) + 4 * restart);
    uint16_t x = bank_word((uint16_t)(LEVEL_STARTS_ADDR + at));
    LevelStart s = { 0 };

    s.x = (uint16_t)(x & ~FACING_LEFT);
    s.facing_left = (x & FACING_LEFT) != 0;
    s.y = bank_word((uint16_t)(LEVEL_STARTS_ADDR + 2 + at));
    s.camera_x = bank_word(camera);
    s.camera_y = bank_word((uint16_t)(camera + 2));
    return s;
}

void system_tables_decode(void)
{
    for (unsigned level = 0; level < LEVELS; level++) {
        gfx_sets[level][0] = (int8_t)cart8(cart_offset(LEVEL_BANK, (uint16_t)(LEVEL_SET_A_ADDR + level)));
        gfx_sets[level][1] = (int8_t)cart8(cart_offset(LEVEL_BANK, (uint16_t)(LEVEL_SET_B_ADDR + level)));
        for (unsigned restart = 0; restart < RESTARTS; restart++)
            starts[level][restart] = start_read((uint8_t)level, (uint8_t)restart);
    }
}
