/*
 * level_maps.c: the level maps (a shared format, data.h): each level's screens, their block lists and block tiles (in
 * the pool, shared by the levels that use the same ones) and its layouts. A level past them holds nothing.
 */
#include "data/data.h"
#include "data/pool.h"
#include "data/store.h"

#define SCREENS 256             /* the screen numbers a level's list holds */
#define LIST_BYTES 132          /* a screen's block list as the original copies it: 64 block words and 4 bytes */
#define LIST_SPACING 128        /* a screen's list starts that far after the one before */
#define LAYOUTS 2

typedef struct Layout {
    uint32_t columns, rows;
    uint32_t screens;           /* columns * rows screen numbers in the pool, row by row */
} Layout;

typedef struct LevelMap {
    uint32_t screens;           /* built (0 in the count byte: 256) */
    uint8_t layers;
    uint8_t screen[SCREENS];    /* the i'th screen built */
    uint32_t lists, tiles;      /* its block lists' and block tiles' places in the pool */
    DataRef metatiles;
    uint32_t layout_count;
    Layout layout[LAYOUTS];
} LevelMap;

static LevelMap maps[LEVEL_MAPS];

void level_maps_store(Store *s) { STORE(s, maps); }

static const LevelMap *map_of(uint16_t level) { return &maps[level % LEVEL_MAPS]; }

unsigned level_map_screens(uint16_t level) { return map_of(level)->screens; }
uint8_t level_map_layers(uint16_t level) { return map_of(level)->layers; }
uint8_t level_map_screen(uint16_t level, unsigned i) { return map_of(level)->screen[i % SCREENS]; }

uint8_t level_screen_list_byte(uint16_t level, uint8_t screen, unsigned i)
{
    return pool8(map_of(level)->lists + (uint32_t)screen * LIST_SPACING + i);
}

uint16_t level_block_tile(uint16_t level, uint16_t block, unsigned k)
{
    return pool16(map_of(level)->tiles + (uint32_t)block + 2u * k);
}

DataRef level_metatiles(uint16_t level) { return map_of(level)->metatiles; }

unsigned level_map_layout_count(uint16_t level) { return map_of(level)->layout_count; }
unsigned level_map_layout_columns(uint16_t level, unsigned layout) { return map_of(level)->layout[layout % LAYOUTS].columns; }
unsigned level_map_layout_rows(uint16_t level, unsigned layout) { return map_of(level)->layout[layout % LAYOUTS].rows; }

uint8_t level_map_layout_screen(uint16_t level, unsigned layout, unsigned i)
{
    const Layout *y = &map_of(level)->layout[layout % LAYOUTS];

    return i < y->columns * y->rows ? pool8(y->screens + i) : 0;
}
