/* mode7_screens.c: decodes data/mode7_screens.c's tables (convert.h): the pictures Mode7ScreenSetup puts up */
#include "data/mode7_screens.c"
#include "convert.h"
#include "data/game_tables.h"
#include "data/video_tables.h"
#include "video/loaded_graphics.h"

/* Mode7ScreenSetup (81:AF3B) takes 256 4bpp tiles and a 32 x 32 map the original reads back from video memory (the
   layers' tiles 0-255 and the backdrop map's first screen) and makes a byte a pixel (Mode7TilesConvert 81:B07E: a pixel's
   four planes to a value, which with the palette row the table at $81:B407 gives for the tile's row of 16 and the
   screen's row flag becomes its colour; 0 stays 0) and the map's words' low bytes in a plane of 128 x 128 cells. The
   tiles and the map are fixed by the cartridge's tables, so it is made here, once. */
#define VIDEO_BANK_81 0x81
#define MODE7_ROWS 0xB407
#define TILES 256
#define MAP_CELLS 32

static void picture_make(Mode7Screen which, uint8_t row_flag, const uint8_t *planar, const uint8_t *map_words)
{
    uint8_t *pixels = mode7_pixels[which], *cells = mode7_cells[which];

    for (int t = 0; t < TILES; t++) {
        const uint8_t *tile = planar + 32 * t;
        uint8_t row = cart8(cart_offset(VIDEO_BANK_81, (uint16_t)(MODE7_ROWS + (uint8_t)((t >> 4) | row_flag))));

        for (int y = 0; y < 8; y++) {
            uint8_t p0 = tile[2 * y], p1 = tile[2 * y + 1];
            uint8_t p2 = tile[16 + 2 * y], p3 = tile[16 + 2 * y + 1];

            for (int x = 0; x < 8; x++) {
                int bit = 7 - x;
                uint8_t px = (uint8_t)((p0 >> bit & 1) | (p1 >> bit & 1) << 1 | (p2 >> bit & 1) << 2 | (p3 >> bit & 1) << 3);

                pixels[t * 64 + y * 8 + x] = px ? (uint8_t)(px | row) : 0;
            }
        }
    }
    memset(cells, 0, MODE7_CELLS);
    for (int y = 0; y < MAP_CELLS; y++)
        for (int x = 0; x < MAP_CELLS; x++)
            cells[y * 128 + x] = map_words[2 * (y * MAP_CELLS + x)];
}

/* What the two screens that put up a picture from several copies have kept when they do: the graphics buffer's places
   as their sets were unpacked into it, and the tiles and map the copies put in the layers' tiles 0-255 and the backdrop
   map's first screen. It starts empty (as the screen's first run does); a place a copy takes from must have been loaded
   by then, or the picture would depend on what came before. */
static struct {
    uint8_t place[GRAPHICS_PLACES], loaded[GRAPHICS_PLACES];
    uint8_t tiles[TILES * 32], map[MAP_CELLS * MAP_CELLS * 2];
} sim;

static void sim_unpack_set(uint8_t set)
{
    UnpackSetEntry e = unpack_set(set);

    if ((uint32_t)e.to + e.graphics.length > GRAPHICS_PLACES)
        convert_die("a set of a Mode 7 picture runs past the graphics places");
    memcpy(sim.place + e.to, e.graphics.bytes, e.graphics.length);
    memset(sim.loaded + e.to, 1, e.graphics.length);
}

/* VramCopy (table 0) or VramCopy2 (table 1) of an entry, keeping what lands in the tiles and map */
static void sim_copy(unsigned table, unsigned entry)
{
    VramCopyEntry e = vram_copy_entry(table, entry);

    if ((uint32_t)e.from + e.bytes > GRAPHICS_PLACES)
        return;
    for (unsigned i = 0; i < e.to.count; i++) {
        const VideoPlace *p = &e.to.at[i];
        const uint8_t *from = sim.place + e.from + p->skip;
        uint32_t at = (uint32_t)e.from;

        if (p->kind == PLACE_TILES && p->object == VIDEO_TILES_LOW && p->first < TILES) {
            unsigned n = p->first + p->count <= TILES ? p->count : TILES - p->first;

            if (e.from + p->skip + 32u * n > GRAPHICS_PLACES)
                convert_die("a Mode 7 picture's tiles are taken from past the graphics places");
            for (uint32_t k = at; k < at + e.bytes; k++)
                if (!sim.loaded[k])
                    convert_die("a Mode 7 picture's tiles are copied from graphics no set of its screen loaded");
            memcpy(&sim.tiles[32u * p->first], from, 32u * n);
        } else if (p->kind == PLACE_MAP && p->object == VIDEO_MAP_BACK && p->x < MAP_CELLS && p->y < MAP_CELLS) {
            for (uint32_t k = at; k < at + e.bytes; k++)
                if (!sim.loaded[k])
                    convert_die("a Mode 7 picture's map is copied from graphics no set of its screen loaded");
            for (unsigned r = 0; r < p->h && p->y + r < MAP_CELLS; r++)
                memcpy(&sim.map[2u * ((p->y + r) * MAP_CELLS + p->x)], from + 2u * r * p->w, 2u * p->w);
        }
    }
}

/* the title: set 4's tiles (from its $0800) and map (from $0000) as they are, the row flag 0 */
#define TITLE_SET 4
#define TITLE_TILES 0x0800
#define TITLE_MAP 0x0000

/* the Genie wheel (game/genie_screen.c): set $17 with copies 9, 10 and 11, then set $2E with copy 5; row flag $10 */
#define GENIE_ROW_FLAG 0x10

/* the ending's fourth scene (game/story_scenes.c): the screen after the story's graphics set 1, and for each scene from
   the first, set $0E and copy 18 of table 0 then the scene's own set and copies 0, 11 and its own of table 1; the
   fourth's picture shows what the first three left in the tiles it does not write; row flag $20 */
#define STORY_ROW_FLAG 0x20
#define STORY_PICTURE_SCENE 3

void mode7_screens_decode(void)
{
    const uint8_t *tiles, *map;
    UnpackSetEntry title = unpack_set(TITLE_SET);

    if (title.graphics.length < TITLE_TILES + TILES * 32u)
        convert_die("the title's Mode 7 picture is not in its set");
    tiles = title.graphics.bytes + TITLE_TILES;
    map = title.graphics.bytes + TITLE_MAP;
    picture_make(MODE7_TITLE, 0, tiles, map);

    memset(&sim, 0, sizeof sim);
    sim_unpack_set(0x17);
    sim_copy(0, 0x3F / 7);
    sim_copy(0, 0x46 / 7);
    sim_copy(0, 0x4D / 7);
    sim_unpack_set(0x2E);
    sim_copy(0, 0x23 / 7);
    picture_make(MODE7_GENIE, GENIE_ROW_FLAG, sim.tiles, sim.map);

    memset(&sim, 0, sizeof sim);
    sim_unpack_set(1);
    for (unsigned scene = 0; scene <= STORY_PICTURE_SCENE; scene++) {
        OpeningScene s = ending_scene(scene);

        sim_unpack_set(0x0E);
        sim_copy(0, 18);
        if (s.gfx_set) {
            sim_unpack_set(s.gfx_set);
            sim_copy(1, 0);
            sim_copy(1, 0x4D / 7);
            sim_copy(1, s.copy);
        }
    }
    picture_make(MODE7_STORY, STORY_ROW_FLAG, sim.tiles, sim.map);
}
