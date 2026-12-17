/*
 * data.h: the cartridge's data as typed tables (plan section 3, "ROM data").
 *
 * data_load() reads assets/game.dat (tools/extract_assets.py: the tables and
 * streams of the player's own cartridge, checked by SHA-1, decoded by
 * tools/convert) once, at init, through nshvc_asset_*. The game sees each
 * table by what it holds, through a reader, and never a bank, an address or a
 * raw read. Data that names other data is passed on as a DataRef, which only
 * data/ looks inside.
 *
 * Who writes a reader (the master's work split, 2026-11-19, PLAN.md): this
 * header holds the loader and the formats more than one area reads (palettes,
 * graphics, level graphics, unpack sets); each area's own tables are in
 * data/<area>_tables.{c,h}, written by the session that converts the routine
 * reading them, from that routine's code.
 */
#ifndef ALADDIN_DATA_H
#define ALADDIN_DATA_H

#include <stdint.h>

#include "video/video_art.h"

/* where more of the data is (a place in data/'s pool or a table's number, as
   the reader that takes it says); opaque outside data/ */
typedef struct DataRef { uint32_t at; } DataRef;

void data_load(void);           /* at init; ends the run with a message when game.dat is missing or not this game's */

/* ---- graphics ---- */

/* the palette loads (video/palette.c's PaletteLoad): load `set` copies
   palette_load_count(set) colours to the palette from colour
   palette_load_first(set) on. The count is the original's: 0 copies 65,536. */
#define PALETTE_LOADS 98
uint16_t palette_load_count(uint8_t set);
uint8_t palette_load_first(uint8_t set);     /* a colour index, 0-255 */
uint16_t palette_load_colour(uint8_t set, uint16_t i);  /* its i'th colour, 15-bit */

/* graphics already unpacked: game.dat keeps every set, part and animation set's graphics as the converter unpacked them
   (the pictures' tiles and maps, in the engine's planar form); `bytes` points into data/'s storage, valid for the run */
typedef struct GraphicsPiece {
    const uint8_t *bytes;
    uint32_t length;
} GraphicsPiece;

/* a level's graphics (video/unpack.c's LevelGraphicsLoad): parts sent to
   video memory, then parts kept one after another in the graphics buffer
   (from its $5800 on) */
typedef struct LevelVramPart {
    GraphicsPiece graphics;
    uint16_t bytes;             /* how many of the bytes go */
    VideoPlaces to;             /* where they go (the layers' tiles) */
} LevelVramPart;
#define LEVEL_GRAPHICS 66       /* the levels the table has (its first list starts after 66 words) */

unsigned level_vram_parts(uint16_t level);
LevelVramPart level_vram_part(uint16_t level, unsigned i);   /* no graphics past the last part */
GraphicsPiece level_kept_graphics(uint16_t level);          /* its kept parts, one after another (none with no parts to video memory) */

/* the sets (video/unpack.c's UnpackSet): set `set`'s graphics go to the
   graphics buffer at `to` */
typedef struct UnpackSetEntry {
    uint16_t to;                /* its place in the graphics buffer (the original's bank $7F) */
    GraphicsPiece graphics;
} UnpackSetEntry;
#define UNPACK_SETS 50          /* $80:F039 on, 7 bytes each; from set 50 the bytes are not sets (banks below $80): no graphics */
UnpackSetEntry unpack_set(uint8_t set);

/* an animation set's graphics (video/unpack.c's AnimSetGraphicsUnpack): the
   set's entry gives its graphics; a length of 0 has none. The record's
   traces read entries only for sets 32 and up (the words for sets 0-31
   would lie in the code at $82:AC18-$AC57, which no trace reads as data),
   so `set` is 32 or more. */
typedef struct AnimSetGraphics {
    GraphicsPiece graphics;     /* the length's low 14 bits / 8 groups of 8 bytes, as the original's (not rounded up) */
    uint16_t length;            /* the entry's word as it is: bits 0-13 the length, bits 14-15 kept */
} AnimSetGraphics;
AnimSetGraphics anim_set_graphics(uint8_t set);
/* the same entries by actor kind (video/level_actor_graphics.c's
   LevelActorGraphicsLoad, which reads them by the kinds a level places):
   its graphics, its extra tile slots (bits 14-15 of the length), and
   the byte at +5 + variant (variant 0-3, from the placement). Kinds below 32
   are reported once: no trace reads their entries. */
GraphicsPiece actor_graphics(uint8_t kind, uint8_t *extra_slots);
uint8_t actor_graphics_variant_byte(uint8_t kind, uint8_t variant);

/* the Mode 7 pictures (video/mode7.c's Mode7ScreenSetup): each already made by the converter from the tiles and map the
   original reads back from video memory: the 256 tiles a byte a pixel (each tile's colours in the palette row the
   original's table gives its row), and the map as the plane takes it (128 x 128 cells, the 32 x 32 map's low bytes at the
   top left) */
typedef enum {
    MODE7_TITLE,                /* the title's, from graphics set 4 */
    MODE7_GENIE,                /* the Genie wheel's, from the graphics its screen copies */
    MODE7_STORY,                /* the ending's fourth scene's */
    MODE7_SCREENS
} Mode7Screen;
#define MODE7_PIXELS (256 * 64)
#define MODE7_CELLS (128 * 128)
typedef struct Mode7Picture {
    const uint8_t *pixels;      /* MODE7_PIXELS */
    const uint8_t *cells;       /* MODE7_CELLS */
} Mode7Picture;
Mode7Picture mode7_picture(Mode7Screen screen);

/* ---- level maps (map/level_map.c's LevelMapBuild, ScreenMapLayout) ----

   A level's map is screens of 32 x 16 tiles, each 8 x 8 blocks of 2 x 2
   tiles; its header gives the screens and the banks their data is in; its
   layouts place the screens in the screen map. */
#define LEVEL_MAPS 66           /* $80:E3DC's words up to the layouts' table at $80:E460 */

unsigned level_map_screens(uint16_t level);             /* screens it builds (the original's count byte: 0 builds 256) */
uint8_t level_map_layers(uint16_t level);               /* the layers on the main and sub screens it sets */
uint8_t level_map_screen(uint16_t level, unsigned i);   /* the i'th screen built: its number in the block lists */
/* screen `screen`'s block list: 64 block words, then 4 more bytes (the
   original copies 132 bytes); `i` a byte offset < 132 */
uint8_t level_screen_list_byte(uint16_t level, uint8_t screen, unsigned i);
/* a block's 2 x 2 tiles: `block` the word from the list, `k` 0 top left,
   1 top right, 2 bottom left, 3 bottom right; a map word */
uint16_t level_block_tile(uint16_t level, uint16_t block, unsigned k);
DataRef level_metatiles(uint16_t level);                /* the start of its metatiles' bank, for the map's readers */

/* a layout: the screens of a `columns` x `rows` area of the screen map,
   row by row. Layout 0 is every level's; layout 1 only where
   level_map_layout_count says 2. */
unsigned level_map_layout_count(uint16_t level);
unsigned level_map_layout_columns(uint16_t level, unsigned layout);
unsigned level_map_layout_rows(uint16_t level, unsigned layout);
uint8_t level_map_layout_screen(uint16_t level, unsigned layout, unsigned i);   /* i < columns * rows */

#endif
