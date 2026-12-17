
/*
 * scroll_tables.c: the scroll layers' tables (scroll_tables.h), decoded
 * once from bank $80.
 */
#include "data/data.h"
#include "data/pool.h"
#include "data/store.h"

#include "data/scroll_tables.h"

#define SCROLL_ENTRIES 16       /* the layers, edges and sides decoded (the game uses 2, 4 and 4); past them the bytes are read as the original's */

/* the metatile bank's words go on past its end, as the original's read did */
uint16_t level_metatile_word(DataRef metatiles, uint16_t metatile, unsigned half)
{
    return pool16(metatiles.at + ((uint32_t)metatile - 0x8000u) + half);
}


static LayerSetupEntry layer_setups[SCROLL_ENTRIES];

static int16_t edge_starts[SCROLL_ENTRIES][2];      /* x, y */

static int16_t draw_steps[SCROLL_ENTRIES];

static uint8_t side_edges[SCROLL_ENTRIES];          /* the edge's index (its record offset / 10) */

static uint8_t side_edge_bits[SCROLL_ENTRIES];

LayerSetupEntry layer_setup_entry(unsigned layer) { return layer_setups[layer % SCROLL_ENTRIES]; }

int16_t edge_start_x(unsigned edge) { return edge_starts[edge % SCROLL_ENTRIES][0]; }

int16_t edge_start_y(unsigned edge) { return edge_starts[edge % SCROLL_ENTRIES][1]; }

int16_t layer_draw_step(unsigned side) { return draw_steps[side % SCROLL_ENTRIES]; }

uint8_t side_edge(unsigned side) { return side_edges[side % SCROLL_ENTRIES]; }

uint8_t side_edge_bit(unsigned side) { return side_edge_bits[side % SCROLL_ENTRIES]; }

/* this file's section of game.dat (store.h) */
void scroll_tables_store(Store *s)
{
    STORE(s, layer_setups);
    STORE(s, edge_starts);
    STORE(s, draw_steps);
    STORE(s, side_edges);
    STORE(s, side_edge_bits);
}
