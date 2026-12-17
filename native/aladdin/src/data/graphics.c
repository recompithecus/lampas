/*
 * graphics.c: the shared graphics: the palette loads, the level graphics lists, the unpack sets and the animation sets'
 * graphics (data.h). The graphics are in game.dat already unpacked, in one blob, each piece once.
 */
#include <stdio.h>

#include "data/data.h"
#include "data/store.h"

/* every set byte, with its first 256 colours (as many as a palette takes) or as many as it has */
#define PALETTE_SETS 256
#define PALETTE_COLOURS 256

typedef struct PaletteLoadSet {
    uint16_t count;
    uint8_t first;
    uint16_t colour[PALETTE_COLOURS];
} PaletteLoadSet;

static PaletteLoadSet palette_loads[PALETTE_SETS];

/* a piece of graphics in the blob: the converter unpacked each once, identical pieces sharing a place */
typedef struct GraphicsRef { uint32_t at, length; } GraphicsRef;

static uint8_t *graphics_blob;
static uint32_t graphics_blob_bytes;

typedef struct LevelVramStored {
    GraphicsRef graphics;
    uint16_t bytes;
    VideoPlaces to;
} LevelVramStored;

typedef struct LevelGraphics {
    uint32_t vram_count;
    LevelVramStored *vram;
    GraphicsRef kept;           /* the kept parts, one after another */
} LevelGraphics;

static LevelGraphics level_graphics[LEVEL_GRAPHICS];

typedef struct UnpackSetStored { uint16_t to; GraphicsRef graphics; } UnpackSetStored;
static UnpackSetStored unpack_sets[256];

#define VARIANTS 4
typedef struct AnimSetStored { GraphicsRef graphics; uint16_t length; } AnimSetStored;
static AnimSetStored anim_graphics[256];
static uint8_t anim_variants[256][VARIANTS];

void graphics_store(Store *s)
{
    store_list(s, &graphics_blob, 1, &graphics_blob_bytes);
    STORE(s, palette_loads);
    for (unsigned level = 0; level < LEVEL_GRAPHICS; level++) {
        LevelGraphics *l = &level_graphics[level];

        store_list(s, &l->vram, sizeof *l->vram, &l->vram_count);
        STORE(s, l->kept);
    }
    STORE(s, unpack_sets);
    STORE(s, anim_graphics);
    STORE(s, anim_variants);
}

static GraphicsPiece piece_of(GraphicsRef r)
{
    GraphicsPiece p;

    p.bytes = graphics_blob + (r.at <= graphics_blob_bytes ? r.at : 0);
    p.length = r.length <= graphics_blob_bytes - (uint32_t)(p.bytes - graphics_blob) ? r.length : 0;
    return p;
}

uint16_t palette_load_count(uint8_t set) { return palette_loads[set].count; }
uint8_t palette_load_first(uint8_t set) { return palette_loads[set].first; }

uint16_t palette_load_colour(uint8_t set, uint16_t i)
{
    return i < PALETTE_COLOURS ? palette_loads[set].colour[i] : 0;
}

unsigned level_vram_parts(uint16_t level) { return level < LEVEL_GRAPHICS ? level_graphics[level].vram_count : 0; }

LevelVramPart level_vram_part(uint16_t level, unsigned i)
{
    LevelVramPart out = { { graphics_blob, 0 }, 0, { 0 } };

    if (level < LEVEL_GRAPHICS && i < level_graphics[level].vram_count) {
        const LevelVramStored *p = &level_graphics[level].vram[i];

        out.graphics = piece_of(p->graphics);
        out.bytes = p->bytes;
        out.to = p->to;
    }
    return out;
}

GraphicsPiece level_kept_graphics(uint16_t level)
{
    GraphicsRef none = { 0, 0 };

    return piece_of(level < LEVEL_GRAPHICS ? level_graphics[level].kept : none);
}

UnpackSetEntry unpack_set(uint8_t set)
{
    UnpackSetEntry e;

    e.to = unpack_sets[set].to;
    e.graphics = piece_of(unpack_sets[set].graphics);
    return e;
}

AnimSetGraphics anim_set_graphics(uint8_t set)
{
    AnimSetGraphics a;

    a.graphics = piece_of(anim_graphics[set].graphics);
    a.length = anim_graphics[set].length;
    return a;
}

static void kind_asked(uint8_t kind)
{
    static int said;

    if (kind < 32 && !said) {
        said = 1;
        fprintf(stderr, "data: actor graphics asked for kind %u: entries below 32 lie in code no trace reads\n", kind);
    }
}

GraphicsPiece actor_graphics(uint8_t kind, uint8_t *extra_slots)
{
    kind_asked(kind);
    if (extra_slots)
        *extra_slots = (uint8_t)(anim_graphics[kind].length >> 14);
    return piece_of(anim_graphics[kind].graphics);
}

uint8_t actor_graphics_variant_byte(uint8_t kind, uint8_t variant)
{
    kind_asked(kind);
    return anim_variants[kind][variant % VARIANTS];
}
