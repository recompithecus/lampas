/*
 * level_maps.c: decodes data/level_maps.c's maps (convert.h). LevelMapBuild's table at $80:E3DC: per level a word, its
 * header's offset from $E3DC. A header: the screen count, the banks of the block lists, the block tiles and the
 * metatiles, the layers byte, then a screen number a screen. A screen's block list is at $8000 + its number * $80 in
 * the block lists' bank; a block word indexes 4 map words at $8000 + the word in the tiles' bank. The layouts' table
 * at $80:E460: per level a word, its entry's offset from $E460: the main layout's offset, then the second's (0: none),
 * each a width less one, a height less one, then the screens row by row. Every sum is the original's, in 16 bits.
 */
#include "data/level_maps.c"
#include "convert.h"

#define MAPS_BANK 0x80
#define MAPS_ADDR 0xE3DC
#define LAYOUTS_ADDR 0xE460
#define LISTS_BYTES (255 * LIST_SPACING + LIST_BYTES)

static uint8_t m8(uint16_t a) { return cart8(cart_offset(MAPS_BANK, a)); }
static uint16_t m16(uint16_t a) { return cart16(cart_offset(MAPS_BANK, a)); }

/* ScreenMapLayout counts each down past 0 (DEC, BPL): a byte below $80 gives it plus one, $80 and up one */
static unsigned counted(uint8_t n) { return n < 0x80 ? n + 1u : 1u; }

void level_maps_decode(void)
{
    for (uint16_t level = 0; level < LEVEL_MAPS; level++) {
        LevelMap *m = &maps[level];
        uint16_t h = (uint16_t)(MAPS_ADDR + m16((uint16_t)(MAPS_ADDR + 2u * level)));
        uint16_t entry = m16((uint16_t)(LAYOUTS_ADDR + 2u * level));

        m->screens = m8(h) ? m8(h) : 256;
        m->layers = m8((uint16_t)(h + 4));
        for (unsigned i = 0; i < SCREENS; i++)
            m->screen[i] = m8((uint16_t)(h + 5 + i));
        m->lists = pool_ref(cart_offset(m8((uint16_t)(h + 1)), 0x8000), LISTS_BYTES);
        m->tiles = pool_ref(cart_offset(m8((uint16_t)(h + 2)), 0x8000), METATILE_BANK_BYTES);
        m->metatiles.at = pool_ref(cart_offset(m8((uint16_t)(h + 3)), 0x8000), METATILE_BANK_BYTES);
        m->layout_count = m16((uint16_t)(LAYOUTS_ADDR + entry + 2u)) ? 2 : 1;
        for (unsigned l = 0; l < LAYOUTS; l++) {
            Layout *y = &m->layout[l];
            uint16_t at = (uint16_t)(LAYOUTS_ADDR + m16((uint16_t)(LAYOUTS_ADDR + entry + 2u * l)));

            y->columns = counted(m8(at));
            y->rows = counted(m8((uint16_t)(at + 1)));
            y->screens = pool_ref(cart_offset(MAPS_BANK, (uint16_t)(at + 2)), y->columns * y->rows);
        }
    }
}
