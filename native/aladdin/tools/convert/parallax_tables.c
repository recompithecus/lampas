/* parallax_tables.c: decodes data/parallax_tables.c's tables from the cartridge (convert.h) */
#include "data/parallax_tables.c"
#include "convert.h"

#define BANDS_BANK 0x80

#define BAND_COUNTS 0xC602

#define BAND_EDGES 0xC606

static uint16_t band_word(uint16_t addr) { return cart16(cart_offset(BANDS_BANK, addr)); }

void parallax_tables_decode(void)
{
    for (unsigned at = 0; at < BAND_OFFSETS; at++) {
        band_counts[at] = band_word((uint16_t)(BAND_COUNTS + at));
        band_edges[at] = band_word((uint16_t)(BAND_EDGES + at));
    }
}
