/*
 * level_picture.c: a level's picture composed from the cartridge's level data (level_picture.h). The level is loaded as
 * LevelLoad does it (the same calls), from empty tiles and maps, and the play field and the backdrop are drawn from the
 * screen map, the metatiles, the layers' tiles as the load wrote them (video_layer_tiles) and the palette,
 * in Mode 1's order: field high priority, backdrop high priority, field, backdrop. Sprites, text and the status line are
 * not in it. Nothing of the original's. Moved here from the developer's map dump (system/dev_mapdump.c), which uses it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/data.h"
#include "data/level_tables.h"
#include "data/scroll_tables.h"
#include "game/beaten.h"
#include "game/game.h"
#include "level/level.h"
#include "nshvc/nshvc.h"
#include "map/map.h"
#include "system/state.h"
#include "system/system.h"
#include "video/level_maps.h"
#include "video/level_picture.h"
#include "video/video.h"
#include "video/video_internal.h"
#include "video/view.h"

#define TRANSPARENT_MAGENTA 0xFF00FFu
#define EMPTY_GREY 0x404040u

static const uint8_t *layer_tiles;     /* the layers' tiles, 32 bytes a tile, after PicLevelLoad */
static uint32_t layer_tile_count;

Pic PicNew(int w, int h)
{
    Pic p;

    p.w = w;
    p.h = h;
    p.px = calloc((size_t)w * h, sizeof *p.px);
    p.opaque = calloc((size_t)w * h, 1);
    if (!p.px || !p.opaque) {
        fprintf(stderr, "level picture: no memory for a %d x %d picture\n", w, h);
        exit(1);
    }
    return p;
}

void PicFree(Pic *p)
{
    free(p->px);
    free(p->opaque);
}

uint32_t PicRgb(uint16_t c)
{
    unsigned r = c & 31, gr = c >> 5 & 31, b = c >> 10 & 31;

    /* a 5 bit channel to 8 bits as the engine does: its bits repeated */
    return (r << 3 | r >> 2) << 16 | (gr << 3 | gr >> 2) << 8 | (b << 3 | b >> 2);
}

unsigned PicLayerPixels(uint32_t position)
{
    return (position >> 8) & 0xFFFFu;
}

/* the 4bpp pixel (0-15) at column x, row y of tile n of the layers' tiles (32 bytes, SNES planar: a row's planes 0
   and 1 in bytes 2y, 2y + 1, then its planes 2 and 3 16 bytes on) */
static unsigned tile_pixel(unsigned n, unsigned x, unsigned y)
{
    const uint8_t *t;
    unsigned bit = 7 - x;

    if (!layer_tiles || n >= layer_tile_count)
        return 0;
    t = layer_tiles + 32u * n;
    return (t[2 * y] >> bit & 1u) | (t[2 * y + 1] >> bit & 1u) << 1 | (t[16 + 2 * y] >> bit & 1u) << 2
           | (t[16 + 2 * y + 1] >> bit & 1u) << 3;
}

/* a map word's 8 x 8 tile into the picture at x, y; colour 0 as `zero` says */
void PicDrawTile(Pic *p, int x, int y, uint16_t word, int zero)
{
    unsigned n = word & 0x3FF, pal = word >> 10 & 7;
    int hflip = word >> 14 & 1, vflip = word >> 15 & 1;

    for (int ty = 0; ty < 8; ty++)
        for (int tx = 0; tx < 8; tx++) {
            unsigned c = tile_pixel(n, (unsigned)(hflip ? 7 - tx : tx), (unsigned)(vflip ? 7 - ty : ty));
            int px = x + tx, py = y + ty;
            size_t at;

            if (px < 0 || py < 0 || px >= p->w || py >= p->h)
                continue;
            at = (size_t)py * p->w + px;
            if (c) {
                p->px[at] = PicRgb(g.palette[pal * 16 + c]);
                p->opaque[at] = (uint8_t)(1 + (word >> 13 & 1));   /* 1 opaque, 2 opaque in a tile of the high priority */
            } else if (zero == PIC_ZERO_MAGENTA) {
                p->px[at] = TRANSPARENT_MAGENTA;
            } else {
                p->px[at] = PicRgb(g.palette[0]);
            }
        }
}

/* the word of the screen map at place `place`, as the scroll layers read it (video/scroll_layer.c screen_at) */
uint16_t PicPlaceWord(unsigned place)
{
    return g.screen_map.places[place % SCREEN_MAP_PLACES];
}

Pic PicLayout(unsigned first, unsigned cols, unsigned rows, int zero, int left, int top, int w, int h)
{
    Pic p = PicNew(w, h);
    DataRef metatiles = level_metatiles(g.map_level);

    for (unsigned r = 0; r < rows; r++)
        for (unsigned c = 0; c < cols; c++) {
            uint16_t word = PicPlaceWord(first + r * 32 + c);
            int sx = (int)(c * PIC_SCREEN) - left, sy = (int)(r * PIC_SCREEN) - top;

            if (sx >= w || sy >= h || sx + PIC_SCREEN <= 0 || sy + PIC_SCREEN <= 0)
                continue;
            if (word & 0x8000) {
                for (int y = 0; y < PIC_SCREEN; y++)
                    for (int x = 0; x < PIC_SCREEN; x++)
                        if (sx + x >= 0 && sy + y >= 0 && sx + x < w && sy + y < h)
                            p.px[(size_t)(sy + y) * p.w + sx + x] = EMPTY_GREY;
                continue;
            }
            for (unsigned my = 0; my < 16; my++)
                for (unsigned mx = 0; mx < 16; mx++) {
                    unsigned at = (unsigned)(word + 2 * (my * 16 + mx)) / 2u;
                    uint16_t meta = (uint16_t)((at < LEVEL_TILES_WORDS ? g.level_tiles[at] : 0) | 0x8000);

                    for (unsigned half = 0; half < 4; half++)
                        PicDrawTile(&p, sx + (int)(mx * 16 + (half & 1) * 8), sy + (int)(my * 16 + (half >> 1) * 8),
                                    level_metatile_word(metatiles, meta, half * 2), zero);
                }
        }
    return p;
}

/* the field over the backdrop; the backdrop's pixel under the field's (x, y) is its own at (x + ox, y + oy). The
   order is Mode 1's: field high priority, backdrop high priority, field, backdrop. */
Pic PicCompose(const Pic *field, const Pic *back, int ox, int oy)
{
    Pic p = PicNew(field->w, field->h);

    for (int y = 0; y < field->h; y++)
        for (int x = 0; x < field->w; x++) {
            size_t at = (size_t)y * field->w + x;
            int bx = x + ox, by = y + oy;

            int inside = bx >= 0 && by >= 0 && bx < back->w && by < back->h;
            size_t bat = inside ? (size_t)by * back->w + bx : 0;
            unsigned fo = field->opaque[at], bo = inside ? back->opaque[bat] : 0;

            if (fo == 2 || (fo && bo != 2))
                p.px[at] = field->px[at];
            else if (inside && bo)
                p.px[at] = back->px[bat];
            else
                p.px[at] = PicRgb(g.palette[0]);
        }
    return p;
}

void PicLevelLoad(unsigned level, PicLoaded *loaded)
{
    static const uint8_t no_tiles[1024 * 32];

    /* the tiles and the backdrop's maps empty first, so the picture has only what this level's load wrote */
    video_tiles_put(VIDEO_TILES_LOW, 0, no_tiles, 1024);
    video_map_fill(VIDEO_MAP_BACK, 0, 0, 64, 32, 0);
    video_map_fill(VIDEO_MAP_BACK_TALL, 0, 0, 64, 64, 0);
    g.level = (uint16_t)level;
    g.level_restart = 0;
    LevelRamSetup();
    DisplayDefaults();
    LevelMapBuild();
    LevelScreenSetup();
    LayersFill();
    LevelSpotsSet();
    TileBehaviourLoad();
    LevelBackdropStart();
    loaded->field_x = PicLayerPixels(g.layers[0].scroll_x);
    loaded->field_y = PicLayerPixels(g.layers[0].scroll_y);
    ParallaxUpdate();
    BgFollowLayers();
    loaded->back_x = PicLayerPixels(g.layers[1].scroll_x);
    loaded->back_y = PicLayerPixels(g.layers[1].scroll_y);
    layer_tiles = video_layer_tiles(&layer_tile_count);
}

int LevelPicture(unsigned level, uint32_t *rgb)
{
    PicLoaded ld;
    unsigned cols, rows, bcols = 0, brows = 0;
    int ox, oy, px, py, cx, cy;
    Pic field, back, both;

    if (level >= LEVEL_MAPS || level_map_screens(level) == 0)
        return 0;
    PicLevelLoad(level, &ld);
    cols = level_map_layout_columns(level, 0);
    rows = level_map_layout_rows(level, 0);
    if (level_map_layout_count(level) > 1) {
        bcols = level_map_layout_columns(level, 1);
        brows = level_map_layout_rows(level, 1);
    }
    /* the window's rows are the layer's from scroll y + 1; the backdrop's pixel under the field's (x, y) is its own at
       (x + ox, y + oy) */
    ox = (int)ld.back_x - (int)ld.field_x;
    oy = (int)ld.back_y - (int)ld.field_y;
    field = PicLayout(0x21, cols, rows, PIC_ZERO_MAGENTA, (int)ld.field_x, (int)ld.field_y + PIC_LINE_OFFSET, PIC_SCREEN, PIC_WINDOW_H);
    if (bcols)
        back = PicLayout(0x221, bcols, brows, PIC_ZERO_BACKDROP, (int)ld.field_x + ox, (int)ld.field_y + PIC_LINE_OFFSET + oy,
                         PIC_SCREEN, PIC_WINDOW_H);
    else
        back = PicNew(PIC_SCREEN, PIC_WINDOW_H);
    both = PicCompose(&field, &back, 0, 0);
    /* centred on where the player stands, kept inside the window */
    px = (int)view_pos((uint16_t)(g.actors[0].x >> 8)) - (int)ld.field_x;
    py = (int)((g.actors[0].y >> 8) & 0xFFFF) - (int)ld.field_y;
    cx = px - LEVEL_PICTURE_W / 2;
    cy = py - LEVEL_PICTURE_H / 2;
    cx = cx < 0 ? 0 : cx > PIC_SCREEN - LEVEL_PICTURE_W ? PIC_SCREEN - LEVEL_PICTURE_W : cx;
    cy = cy < 0 ? 0 : cy > PIC_WINDOW_H - LEVEL_PICTURE_H ? PIC_WINDOW_H - LEVEL_PICTURE_H : cy;
    for (int y = 0; y < LEVEL_PICTURE_H; y++)
        memcpy(rgb + (size_t)y * LEVEL_PICTURE_W, both.px + (size_t)(cy + y) * both.w + cx, LEVEL_PICTURE_W * sizeof *rgb);
    PicFree(&field);
    PicFree(&back);
    PicFree(&both);
    return 1;
}

/* ---- the file: "LPIC", version 1, count, width, height, then per picture its level and w x h pixels, all 32 bit little
   endian, then FNV-1a 32 of everything before ---- */
#define FILE_NAME "level_pictures.dat"
#define FILE_VERSION 1u
#define PIXELS (LEVEL_PICTURE_W * LEVEL_PICTURE_H)

static uint32_t fnv(uint32_t h, const uint8_t *p, size_t n)
{
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

void LevelPicturesMake(uint64_t update)
{
    const char *path = getenv("ALADDIN_MAKE_PICTURES");
    static uint32_t rgb[PIXELS];
    uint8_t head[20], word[4];
    uint32_t sum = 2166136261u;
    FILE *f;

    if (!path || !*path || update != 1)
        return;
    f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "make pictures: cannot write %s\n", path);
        exit(1);
    }
    memcpy(head, "LPIC", 4);
    put32(head + 4, FILE_VERSION);
    put32(head + 8, BEATEN_LEVELS);
    put32(head + 12, LEVEL_PICTURE_W);
    put32(head + 16, LEVEL_PICTURE_H);
    fwrite(head, sizeof head, 1, f);
    sum = fnv(sum, head, sizeof head);
    for (unsigned i = 0; i < BEATEN_LEVELS; i++) {
        unsigned level = BeatenListLevel(i);

        if (!LevelPicture(level, rgb)) {
            fprintf(stderr, "make pictures: level $%02X has no picture\n", level);
            exit(1);
        }
        put32(word, level);
        fwrite(word, 4, 1, f);
        sum = fnv(sum, word, 4);
        for (unsigned k = 0; k < PIXELS; k++) {
            put32(word, 0xFF000000u | rgb[k]);
            fwrite(word, 4, 1, f);
            sum = fnv(sum, word, 4);
        }
    }
    put32(word, sum);
    fwrite(word, 4, 1, f);
    fclose(f);
    printf("make pictures: %u levels, %s\n", (unsigned)BEATEN_LEVELS, path);
    fflush(NULL);
    exit(0);
}
