/*
 * between.c: pictures between updates (between.h).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "actor/code_table.h"
#include "system/runahead.h"
#include "system/state.h"
#include "video/between.h"
#include "video/slot_gfx.h"
#include "video/video.h"
#include "video/video_internal.h"
#include "video/view.h"

#define KEPT_MAX 32
#define BRIGHTNESS_STEPS_MAX 2      /* a fade's steps are eased over up to this many updates (FRAMERATE.md, R4) */
#define WINDOW_STEPS_MAX 3          /* the windows' */
#define MODE7_STEPS_MAX 8           /* Mode 7's matrix and centre (the Genie wheel's slowing turns) */
#define MODE7_SCALE_STEPS_MAX 24    /* Mode 7's scales (the ending's spin-zoom grows its zoom every 24 updates) */

static uint64_t updates;            /* updates ended */
static int no_steps;                /* ALADDIN_DEV_NO_STEPS: every track eased over one update (R3's pictures) */

/* ---- the world: g and the registered video parts, kept at its steps ---- */

typedef struct Kept {
    void *live;
    void *was;                      /* at the world's step before its newest */
    void *now;                      /* at its newest step */
    void *aside;                    /* the live state, put aside while a picture draws from "was" */
    size_t bytes;
    int owned;                  /* its owner hashes and snapshots it (it holds pointers or a handle): the generic ones leave it */
    size_t elem;                /* an array sized by the view (the sprite lists): the size of an element, and */
    uint32_t (*count)(void);    /* how many the view uses; the layout mark takes the name alone, the snapshot and the hash the used part */
    const char *name;
} Kept;

static Kept kept[KEPT_MAX];
static unsigned kept_count;
/* the world at its step before its newest and at its newest: two buffers whose roles turn at each step, so a step copies the
   world once, into the older */
static GameState g_steps[2], g_aside;
static GameState *g_was = &g_steps[0], *g_now = &g_steps[1];
static int have_was;            /* an update has ended, so "was" is a world */
static int in_update;
static int drawing;             /* a picture is drawing from "was" */
static float amount;            /* how far the easing in hand goes: the world's while a picture draws */
static float between_drawn;     /* the picture's between */

static uint64_t world_at;       /* the update of the world's newest step */
static unsigned world_steps = 1;/* the updates it is eased over */
static int play_turned;         /* the play loop turned in this update (between_play_turn) */
static uint64_t last_turn;
static unsigned slow;           /* the slow motion's wait (g.play_wait at its last turn), 0 outside it */

static void *zalloc(size_t bytes)
{
    void *p = calloc(1, bytes);

    if (!p) {
        fprintf(stderr, "between: no memory for a kept part of %zu bytes\n", bytes);
        exit(2);
    }
    return p;
}

void between_keep_named(void *p, size_t bytes, const char *name)
{
    if (kept_count == KEPT_MAX) {
        fprintf(stderr, "between: more than %d kept parts\n", KEPT_MAX);
        exit(2);
    }
    kept[kept_count].live = p;
    kept[kept_count].was = zalloc(bytes);
    kept[kept_count].now = zalloc(bytes);
    kept[kept_count].aside = zalloc(bytes);
    kept[kept_count].bytes = bytes;
    kept[kept_count].name = name;
    kept_count++;
}

static void *regrow(void *p, size_t old, size_t bytes)
{
    void *q = realloc(p, bytes);

    if (!q) {
        fprintf(stderr, "between: no memory for a kept part of %zu bytes\n", bytes);
        exit(2);
    }
    if (bytes > old)
        memset((uint8_t *)q + old, 0, bytes - old);
    return q;
}

void between_owned(const void *live)
{
    for (unsigned i = 0; i < kept_count; i++)
        if (kept[i].live == live)
            kept[i].owned = 1;
}

void between_variable(const void *live, size_t elem, uint32_t (*count)(void))
{
    for (unsigned i = 0; i < kept_count; i++)
        if (kept[i].live == live) {
            kept[i].elem = elem;
            kept[i].count = count;
        }
}

/* the part's bytes that matter: all of a fixed part; of an array sized by the view, the elements the view uses */
static size_t kept_used(unsigned i)
{
    size_t used;

    if (!kept[i].count)
        return kept[i].bytes;
    used = kept[i].elem * kept[i].count();
    return used < kept[i].bytes ? used : kept[i].bytes;
}

unsigned between_kept_count(void)
{
    return kept_count;
}

void between_kept_at(unsigned i, const char **name, void **live, size_t *used, size_t *total, int *owned)
{
    *name = kept[i].name;
    *live = kept[i].live;
    *used = kept_used(i);
    *total = kept[i].bytes;
    *owned = kept[i].owned;
}

/* a kept part set anew in "was" and "now" from its live state: the view following the window (VIEW.md 4.8) has no eased slide between two shapes,
   and the picture of the update it changes in draws the new one */
void between_reset_part(const void *live)
{
    for (unsigned i = 0; i < kept_count; i++)
        if (kept[i].live == live) {
            memcpy(kept[i].was, live, kept[i].bytes);
            memcpy(kept[i].now, live, kept[i].bytes);
        }
}

void between_rekeep(void *old, void *p, size_t bytes)
{
    for (unsigned i = 0; i < kept_count; i++)
        if (kept[i].live == old) {
            kept[i].was = regrow(kept[i].was, kept[i].bytes, bytes);
            kept[i].now = regrow(kept[i].now, kept[i].bytes, bytes);
            kept[i].aside = regrow(kept[i].aside, kept[i].bytes, bytes);
            kept[i].live = p;
            kept[i].bytes = bytes;
            return;
        }
}

/* the live state put aside and "was" put in its place (a picture may change what it draws from, as easing does: the
   "was" copies stay as the world's step left them, for the next picture) */
/* two buffers' roles swapped (no copy): the world's, and a kept part's */
static void swap_state(GameState **a, GameState **b)
{
    GameState *t = *a;

    *a = *b;
    *b = t;
}

static void swap_ptr(void **a, void **b)
{
    void *t = *a;

    *a = *b;
    *b = t;
}

static void enter_was(void)
{
    memcpy(&g_aside, &g, sizeof g);
    memcpy(&g, g_was, sizeof g);
    for (unsigned i = 0; i < kept_count; i++) {
        memcpy(kept[i].aside, kept[i].live, kept[i].bytes);
        memcpy(kept[i].live, kept[i].was, kept[i].bytes);
    }
}

static void leave_was(void)
{
    memcpy(&g, &g_aside, sizeof g);
    for (unsigned i = 0; i < kept_count; i++)
        memcpy(kept[i].live, kept[i].aside, kept[i].bytes);
}

void between_play_turn(void)
{
    play_turned = 1;
}

/* ---- the brightness and the windows: tracks of their own ---- */

/* A step that comes before the track's easing to its newest has ended starts from where the pictures had got to (the
   brightness in 256ths, the windows by their step before the last with how far they had gone), so no picture jumps */
static int bright_from, bright_now;  /* where the brightness eases from, in 256ths of a level; its newest level */
static uint64_t bright_at;
static unsigned bright_steps;       /* 0: its newest change was not a fade's step (the world's own is shown) */

static GameState *win_prev, *win_was, *win_now;    /* the state at the windows' last three steps */
static float win_from;              /* how far the easing from win_prev to win_was had gone when win_now came */
static uint32_t win_hash;
static uint64_t win_at;
static unsigned win_steps = 1;

/* how far a track is from its step before to its newest, a picture `b` past the newest update: the updates since its
   newest step and b, over the updates it is eased over */
static float track_amount(uint64_t at, unsigned steps, float b)
{
    float t;

    if (!steps)
        return 1.0f;
    t = ((float)(updates - at) + b) / (float)steps;
    return t > 1.0f ? 1.0f : t < 0.0f ? 0.0f : t;
}

/* A track of numbers (Mode 7's): its values at its last three steps, eased as the windows' are */
typedef struct NumTrack {
    unsigned n, cap;
    int32_t prev[6], was[6], now[6];
    float from;
    uint64_t at;
    unsigned steps;
} NumTrack;

static NumTrack m7_matrix = { .n = 6, .cap = MODE7_STEPS_MAX }, m7_scale = { .n = 4, .cap = MODE7_SCALE_STEPS_MAX };

static void num_values(const NumTrack *k, int32_t v[6])
{
    if (k == &m7_matrix) {
        for (int i = 0; i < 4; i++)
            v[i] = g.m7_matrix[i];
        v[4] = (int16_t)g.m7_centre_x;
        v[5] = (int16_t)g.m7_centre_y;
    } else {
        for (int i = 0; i < 4; i++)
            v[i] = g.mode7_scale[i];
    }
}

static void num_start(NumTrack *k)
{
    num_values(k, k->now);
    memcpy(k->was, k->now, sizeof k->now);
    memcpy(k->prev, k->now, sizeof k->now);
    k->from = 1.0f;
    k->steps = 1;
}

static void num_step(NumTrack *k)
{
    int32_t v[6] = { 0 };
    uint64_t gap = updates - k->at;

    num_values(k, v);
    if (!memcmp(v, k->now, sizeof v))
        return;
    k->from = track_amount(k->at, k->steps, 0.0f);
    k->steps = no_steps ? 1 : gap < k->cap ? (unsigned)gap : k->cap;
    memcpy(k->prev, k->was, sizeof v);
    memcpy(k->was, k->now, sizeof v);
    memcpy(k->now, v, sizeof v);
    k->at = updates;
}

/* a number from a to c, t of the way, the shorter way round in 16 bits; a when they are more than `far` apart */
static double num_ease(double a, double c, double t, int32_t far)
{
    double d = fmod(c - a, 65536.0);

    if (d < 0)
        d += 65536.0;
    if (d >= 32768.0)
        d -= 65536.0;
    return d > far || d < -far ? a : a + d * t;
}

/* value i of a track as a picture shows it: from where the pictures had got to at its newest step, to its newest;
   the newest exactly at the step's end */
static double num_value(const NumTrack *k, unsigned i, int32_t far)
{
    float t = track_amount(k->at, k->steps, between_drawn);
    double from;

    if (t >= 1.0f)
        return k->now[i];
    from = k->from >= 1.0f ? k->was[i] : num_ease(k->prev[i], k->was[i], k->from, far);
    return num_ease(from, k->now[i], t, far);
}

int between_mode7(int16_t matrix[4], int16_t centre[2], int32_t scale_fx[4])
{
    if (!drawing)
        return 0;
    for (int i = 0; i < 4; i++)
        matrix[i] = (int16_t)(int32_t)floor(num_value(&m7_matrix, (unsigned)i, 0x2000));
    centre[0] = (int16_t)(int32_t)floor(num_value(&m7_matrix, 4, 0x2000));
    centre[1] = (int16_t)(int32_t)floor(num_value(&m7_matrix, 5, 0x2000));
    for (int i = 0; i < 4; i++)
        scale_fx[i] = (int32_t)floor(num_value(&m7_scale, (unsigned)i, 64) * 256.0);
    return 1;
}

static void tracks_step(void)
{
    int b = g.brightness & 15;
    uint32_t h = video_lines_windows_hash();

    if (b != bright_now) {
        uint64_t gap = updates - bright_at;
        /* where the pictures had got to: this update's picture at between 0 by the easing so far */
        int shown = bright_steps ? bright_from + (int)floorf((float)(bright_now * 256 - bright_from) *
                                                             track_amount(bright_at, bright_steps, 0.0f))
                                 : bright_now * 256;

        bright_steps = no_steps || (b != bright_now + 1 && b != bright_now - 1) ? 0
                       : gap < BRIGHTNESS_STEPS_MAX ? (unsigned)gap : BRIGHTNESS_STEPS_MAX;
        bright_from = bright_steps ? shown : b * 256;
        bright_now = b;
        bright_at = updates;
    }
    num_step(&m7_matrix);
    num_step(&m7_scale);
    if (h != win_hash) {
        uint64_t gap = updates - win_at;

        win_from = track_amount(win_at, win_steps, 0.0f);
        win_steps = no_steps ? 1 : gap < WINDOW_STEPS_MAX ? (unsigned)gap : WINDOW_STEPS_MAX;
        {   /* prev <- was <- now, by turning the three buffers' roles; the oldest takes the world */
            GameState *oldest = win_prev;

            win_prev = win_was;
            win_was = win_now;
            win_now = oldest;
        }
        memcpy(win_now, &g, sizeof g);
        win_hash = h;
        win_at = updates;
    }
}

/* every track at rest on the live world: nothing is being eased (a start, or a snapshot's load) */
static void tracks_start(void)
{
    if (!win_prev) {
        win_prev = zalloc(sizeof *win_prev);
        win_was = zalloc(sizeof *win_was);
        win_now = zalloc(sizeof *win_now);
    }
    memcpy(win_prev, &g, sizeof g);
    memcpy(win_was, &g, sizeof g);
    memcpy(win_now, &g, sizeof g);
    win_from = 1.0f;
    win_hash = video_lines_windows_hash();
    num_start(&m7_matrix);
    num_start(&m7_scale);
    win_steps = 1;
    win_at = updates;
    bright_now = g.brightness & 15;
    bright_from = bright_now * 256;
    bright_steps = 0;
    bright_at = updates;
    m7_matrix.at = m7_scale.at = updates;
}

uint32_t between_brightness(void)
{
    int v;

    if (!drawing || !bright_steps)
        return (uint32_t)(g.brightness & 15) << 8;
    v = bright_from + (int)floorf((float)(bright_now * 256 - bright_from) * track_amount(bright_at, bright_steps, between_drawn));
    return (uint32_t)v;
}

int between_windows(const GameState **prev, float *from, const GameState **was, const GameState **now, float *at)
{
    if (!drawing)
        return 0;
    *prev = win_prev;
    *from = win_from;
    *was = win_was;
    *now = win_now;
    *at = track_amount(win_at, win_steps, between_drawn);
    return 1;
}

/* ---- for the easing, while a picture draws ---- */

int between_easing(void)
{
    return drawing;
}

int between_fractions(void)
{
    static int known, whole;

    if (!known) {
        known = 1;
        whole = getenv("ALADDIN_DEV_WHOLE_PIXELS") != NULL;    /* the developer's: places in whole pixels (behind.sh) */
    }
    return drawing && !whole;
}

int64_t between_ease_fx(int64_t was, int64_t now, unsigned bits, int64_t far)
{
    int64_t period = (int64_t)1 << bits, d = (now - was) % period;

    if (d < 0)
        d += period;
    if (d >= period / 2)
        d -= period;
    if (!drawing || d > far || d < -far)
        return was;
    return was + (int64_t)floor((double)d * (double)amount);
}

float between_amount(void)
{
    return amount;
}

float between_amount_set(float at)
{
    float was = amount;

    amount = at;
    return was;
}

const GameState *between_now(void)
{
    return drawing ? g_now : &g;
}

const void *between_now_of(const void *live)
{
    for (unsigned i = 0; drawing && i < kept_count; i++)
        if (kept[i].live == live)
            return kept[i].now;
    return live;
}

int32_t between_ease(int64_t was, int64_t now, unsigned frac_bits, unsigned bits, int32_t far)
{
    int64_t period = (int64_t)1 << bits, d = (now - was) % period, at;

    if (d < 0)
        d += period;
    if (d >= period / 2)
        d -= period;                    /* the shorter way round */
    if (!drawing || d > ((int64_t)far << frac_bits) || d < -((int64_t)far << frac_bits))
        return 0;                       /* not moving smoothly: shown where the update before left it */
    at = was + (int64_t)floor((double)d * (double)amount);     /* the eased place, in fractions */
    return (int32_t)((at >> frac_bits) - (was >> frac_bits));
}

/* ---- a copy of what the game has written to the engine's tiles, maps and palette (the engine has no read back): the
   snapshot's engine art (FRAMERATE.md section 10). A write is copied when it is held, never from an ahead step. ---- */

enum { SH_TILES, SH_MAP };

typedef struct Shadow {
    char name[24];
    uint8_t kind;
    uint32_t id;                        /* the engine object's id in this process */
    uint32_t unit;                      /* bytes a tile; a map's cell is 2 */
    uint32_t units;                     /* tiles; map cells */
    uint32_t w;                         /* a map's width */
    uint8_t *data;
} Shadow;

#define SHADOW_MAX 32
static Shadow shadows[SHADOW_MAX];
static unsigned shadow_count;
static uint16_t palette_shadow[PALETTE_ENTRIES];

static Shadow *shadow_make(const char *name, uint8_t kind, uint32_t id, uint32_t unit, uint32_t units, uint32_t w)
{
    Shadow *s;

    if (shadow_count == SHADOW_MAX) {
        fprintf(stderr, "between: more than %d shadowed engine objects\n", SHADOW_MAX);
        exit(2);
    }
    s = &shadows[shadow_count++];
    snprintf(s->name, sizeof s->name, "%s", name);
    s->kind = kind;
    s->id = id;
    s->unit = unit;
    s->units = units;
    s->w = w;
    s->data = calloc(units, unit);
    if (!s->data) {
        fprintf(stderr, "between: no memory for a shadow of %u x %u bytes\n", units, unit);
        exit(2);
    }
    return s;
}

void between_tiles_made(nshvc_tiles t, const char *name, uint32_t count, uint32_t bytes_per_tile)
{
    shadow_make(name, SH_TILES, t.id, bytes_per_tile, count, 0);
}

void between_map_made(nshvc_map m, const char *name, uint32_t w, uint32_t h)
{
    shadow_make(name, SH_MAP, m.id, 2, w * h, w);
}

static Shadow *shadow_of(uint8_t kind, uint32_t id)
{
    for (unsigned i = 0; i < shadow_count; i++)
        if (shadows[i].kind == kind && shadows[i].id == id)
            return &shadows[i];
    return NULL;
}

static void shadow_tiles(uint32_t object, uint32_t first, const void *data, uint32_t count, size_t bytes)
{
    Shadow *s = shadow_of(SH_TILES, object);

    if (!s || runahead_ahead())
        return;
    if (count == 0 || bytes != (size_t)count * s->unit || (uint64_t)first + count > s->units) {
        fprintf(stderr, "between: a write of %u tiles (%zu bytes) at %u does not fit the shadow %s\n", count, bytes, first, s->name);
        exit(2);
    }
    memcpy(s->data + (size_t)first * s->unit, data, bytes);
}

/* a tile set's shadow: the bytes the game wrote, a tile `unit` bytes (planar), `*count` tiles; NULL if the set has none */
const uint8_t *between_tiles_shadow(nshvc_tiles t, uint32_t *count)
{
    Shadow *s = shadow_of(SH_TILES, t.id);

    if (!s)
        return NULL;
    *count = s->units;
    return s->data;
}

const uint16_t *between_map_shadow(nshvc_map m)
{
    Shadow *s = shadow_of(SH_MAP, m.id);

    return s ? (const uint16_t *)(const void *)s->data : NULL;
}

static void shadow_map(uint32_t object, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *words)
{
    Shadow *s = shadow_of(SH_MAP, object);

    if (!s || runahead_ahead())
        return;
    if ((uint64_t)x + w > s->w || (uint64_t)(y + h) * s->w > s->units) {
        fprintf(stderr, "between: a map write of %u x %u at %u, %u does not fit the shadow %s\n", w, h, x, y, s->name);
        exit(2);
    }
    for (uint32_t r = 0; r < h; r++)
        memcpy(s->data + 2u * ((size_t)(y + r) * s->w + x), words + (size_t)r * w, 2u * w);
}

/* the same for a write of entries: the shadow (and the snapshot) holds a map's cells as words */
static void shadow_entries(uint32_t object, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const nshvc_map_entry *entries)
{
    Shadow *s = shadow_of(SH_MAP, object);

    if (!s || runahead_ahead())
        return;
    for (uint32_t r = 0; r < h; r++) {
        uint16_t words[64];

        for (uint32_t i = 0; i < w; i += 64) {
            uint32_t run = w - i < 64 ? w - i : 64;

            for (uint32_t k = 0; k < run; k++) {
                const nshvc_map_entry *e = &entries[(size_t)r * w + i + k];

                words[k] = (uint16_t)((e->tile & 0x3FF) | (e->palette & 7) << 10 | (e->priority != 0) << 13 |
                                      (e->hflip != 0) << 14 | (e->vflip != 0) << 15);
            }
            shadow_map(object, x + i, y + r, run, 1, words);
        }
    }
}

static void shadow_palette(uint32_t first, uint32_t count, const uint16_t *bgr15)
{
    if (runahead_ahead())
        return;
    if ((uint64_t)first + count > PALETTE_ENTRIES) {
        fprintf(stderr, "between: a palette write of %u at %u is past the shadow\n", count, first);
        exit(2);
    }
    memcpy(palette_shadow + first, bgr15, 2u * count);
}

/* ---- the held engine writes ---- */

enum { HOLD_TILES, HOLD_MAP, HOLD_MAP_SNES, HOLD_PALETTE };

typedef struct Held {
    uint8_t kind;
    uint32_t object;                    /* the tiles' or map's id */
    uint32_t a, b, c, d;                /* first, count, format / x, y, w, h / first, count */
    nshvc_tile_format format;
    size_t at, bytes;                   /* its data in hold_data */
} Held;

static Held *held;
static size_t held_count, held_cap, held_to_step;  /* held_to_step: those made up to the world's newest step */
static uint8_t *hold_data;
static size_t hold_used, hold_cap;

static Held *hold(uint8_t kind, const void *data, size_t bytes)
{
    Held *h;

    if (held_count == held_cap) {
        held_cap = held_cap ? 2 * held_cap : 256;
        held = realloc(held, held_cap * sizeof *held);
    }
    if (hold_used + bytes > hold_cap) {
        while (hold_used + bytes > hold_cap)
            hold_cap = hold_cap ? 2 * hold_cap : 1u << 20;
        hold_data = realloc(hold_data, hold_cap);
    }
    if (!held || !hold_data) {
        fprintf(stderr, "between: no memory to hold %zu bytes of writes\n", bytes);
        exit(2);
    }
    h = &held[held_count++];
    memset(h, 0, sizeof *h);
    h->kind = kind;
    h->at = hold_used;
    h->bytes = bytes;
    memcpy(hold_data + hold_used, data, bytes);
    hold_used += bytes;
    return h;
}

static uint64_t held_sent;          /* writes sent to the engine in all (runahead: those an ahead step sent) */

/* the first n writes held written, in their order; the rest kept */
static void write_held(size_t n)
{
    size_t done_bytes = n < held_count ? held[n].at : hold_used;

    for (size_t i = 0; i < n; i++) {
        const Held *h = &held[i];
        const void *d = hold_data + h->at;

        switch (h->kind) {
        case HOLD_TILES:
            nshvc_tiles_write((nshvc_tiles){ h->object }, h->a, d, h->b, h->format);
            break;
        case HOLD_MAP:
            nshvc_map_write((nshvc_map){ h->object }, h->a, h->b, h->c, h->d, d);
            break;
        case HOLD_MAP_SNES:
            nshvc_map_write_snes((nshvc_map){ h->object }, h->a, h->b, h->c, h->d, d);
            break;
        case HOLD_PALETTE:
            nshvc_palette_write(h->a, h->b, d);
            break;
        }
    }
    for (size_t i = n; i < held_count; i++) {
        held[i - n] = held[i];
        held[i - n].at -= done_bytes;
    }
    if (hold_used > done_bytes)
        memmove(hold_data, hold_data + done_bytes, hold_used - done_bytes);
    held_count -= n;
    hold_used -= done_bytes;
    held_sent += n;
}

void between_tiles_write(nshvc_tiles t, uint32_t first, const void *data, uint32_t count, nshvc_tile_format f, size_t bytes)
{
    Held *h;

    shadow_tiles(t.id, first, data, count, bytes);
    if (!in_update) {
        nshvc_tiles_write(t, first, data, count, f);
        return;
    }
    h = hold(HOLD_TILES, data, bytes);
    h->object = t.id;
    h->a = first;
    h->b = count;
    h->format = f;
}

void between_map_write(nshvc_map m, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const nshvc_map_entry *entries)
{
    Held *k;

    shadow_entries(m.id, x, y, w, h, entries);
    if (!in_update) {
        nshvc_map_write(m, x, y, w, h, entries);
        return;
    }
    k = hold(HOLD_MAP, entries, (size_t)w * h * sizeof *entries);
    k->object = m.id;
    k->a = x;
    k->b = y;
    k->c = w;
    k->d = h;
}

void between_map_write_snes(nshvc_map m, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *words)
{
    Held *k;

    shadow_map(m.id, x, y, w, h, words);
    if (!in_update) {
        nshvc_map_write_snes(m, x, y, w, h, words);
        return;
    }
    k = hold(HOLD_MAP_SNES, words, (size_t)w * h * sizeof *words);
    k->object = m.id;
    k->a = x;
    k->b = y;
    k->c = w;
    k->d = h;
}

void between_palette_write(uint32_t first, uint32_t count, const uint16_t *bgr15)
{
    Held *h;

    shadow_palette(first, count, bgr15);
    if (!in_update) {
        nshvc_palette_write(first, count, bgr15);
        return;
    }
    h = hold(HOLD_PALETTE, bgr15, (size_t)count * sizeof *bgr15);
    h->a = first;
    h->b = count;
}

/* ---- runahead: the real world saved while ahead steps run, and put back (system/runahead.c) ---- */

static GameState g_saved;
static void *kept_saved[KEPT_MAX];
static size_t kept_saved_bytes[KEPT_MAX];

/* The steps' own state as the real update left it (FRAMERATE.md R4): an ahead step moves the world's, the brightness's,
   the windows' and Mode 7's tracks on as a real one does (its picture eases towards it), and the real world's next update
   must find them as the real update left them. A track the ahead step moved on had its snapshots turned one along: they
   are turned back, with the one that fell off kept here (the world's "was", the windows' oldest) */
static struct {
    uint64_t updates, world_at, last_turn, bright_at, win_at, held_sent;
    unsigned world_steps, slow, bright_steps, win_steps;
    int have_was, bright_from, bright_now;
    uint32_t win_hash;
    float win_from;
    size_t held_count, held_to_step;
    NumTrack m7_matrix, m7_scale;
} steps_saved;
static GameState g_was_saved, win_prev_saved;
static void *kept_was_saved[KEPT_MAX];
static size_t kept_was_saved_bytes[KEPT_MAX];

static void steps_save(void)
{
    steps_saved.updates = updates;
    steps_saved.world_at = world_at;
    steps_saved.last_turn = last_turn;
    steps_saved.bright_at = bright_at;
    steps_saved.win_at = win_at;
    steps_saved.held_sent = held_sent;
    steps_saved.world_steps = world_steps;
    steps_saved.slow = slow;
    steps_saved.bright_steps = bright_steps;
    steps_saved.win_steps = win_steps;
    steps_saved.have_was = have_was;
    steps_saved.bright_from = bright_from;
    steps_saved.bright_now = bright_now;
    steps_saved.win_hash = win_hash;
    steps_saved.win_from = win_from;
    steps_saved.held_count = held_count;
    steps_saved.held_to_step = held_to_step;
    steps_saved.m7_matrix = m7_matrix;
    steps_saved.m7_scale = m7_scale;
    memcpy(&g_was_saved, g_was, sizeof g_was_saved);
    for (unsigned i = 0; i < kept_count; i++) {
        if (kept_was_saved_bytes[i] != kept[i].bytes) {
            kept_was_saved[i] = regrow(kept_was_saved[i], kept_was_saved_bytes[i], kept[i].bytes);
            kept_was_saved_bytes[i] = kept[i].bytes;
        }
        memcpy(kept_was_saved[i], kept[i].was, kept[i].bytes);
    }
    if (win_prev)
        memcpy(&win_prev_saved, win_prev, sizeof win_prev_saved);
}

static void steps_restore(void)
{
    uint64_t sent = held_sent - steps_saved.held_sent;     /* writes the ahead step sent: the first `sent` of those held */

    if (world_at != steps_saved.world_at) {     /* the ahead step was a step of the world: its snapshots turned back */
        /* now <- was, was <- the saved: the two buffers' roles swapped, the saved copied into the older */
        swap_state(&g_now, &g_was);
        memcpy(g_was, &g_was_saved, sizeof g_was_saved);
        for (unsigned i = 0; i < kept_count; i++) {
            swap_ptr(&kept[i].now, &kept[i].was);
            memcpy(kept[i].was, kept_was_saved[i], kept[i].bytes);
        }
    }
    if (win_at != steps_saved.win_at && win_prev) {
        GameState *newest = win_now;    /* now <- was <- prev <- the saved, by turning the roles */

        win_now = win_was;
        win_was = win_prev;
        win_prev = newest;
        memcpy(win_prev, &win_prev_saved, sizeof *win_prev);
    }
    updates = steps_saved.updates;
    world_at = steps_saved.world_at;
    last_turn = steps_saved.last_turn;
    bright_at = steps_saved.bright_at;
    win_at = steps_saved.win_at;
    world_steps = steps_saved.world_steps;
    slow = steps_saved.slow;
    play_turned = 0;
    bright_steps = steps_saved.bright_steps;
    win_steps = steps_saved.win_steps;
    have_was = steps_saved.have_was;
    bright_from = steps_saved.bright_from;
    bright_now = steps_saved.bright_now;
    win_hash = steps_saved.win_hash;
    win_from = steps_saved.win_from;
    m7_matrix = steps_saved.m7_matrix;
    m7_scale = steps_saved.m7_scale;
    /* the writes held: the real ones not yet sent (the ahead step's are dropped); those it sent are in the engine already,
       as the real world's next step would have sent them */
    held_count = steps_saved.held_count - (size_t)sent;
    hold_used = held_count ? held[held_count - 1].at + held[held_count - 1].bytes : 0;
    held_to_step = steps_saved.held_to_step - (size_t)sent;
}

void between_save(void)
{
    steps_save();
    memcpy(&g_saved, &g, sizeof g);
    for (unsigned i = 0; i < kept_count; i++) {
        if (!kept_saved[i] || kept_saved_bytes[i] != kept[i].bytes) {
            kept_saved[i] = realloc(kept_saved[i], kept[i].bytes);
            kept_saved_bytes[i] = kept[i].bytes;
            if (!kept_saved[i]) {
                fprintf(stderr, "between: no memory for a saved part of %zu bytes\n", kept[i].bytes);
                exit(2);
            }
        }
        memcpy(kept_saved[i], kept[i].live, kept[i].bytes);
    }
}

/* a hash of what between_save kept (g and the kept parts): the developer's check that ahead steps leave the real world alone */
static void ptr_to_offset(Actor **at, size_t n)
{
    for (size_t i = 0; i < n; i++)
        at[i] = at[i] ? (Actor *)((uintptr_t)at[i] - (uintptr_t)&g) : (Actor *)~(uintptr_t)0;
}

uint64_t between_saved_hash(uint64_t h, int parts)
{
    static GameState flat;      /* g_saved with its pointers into g as offsets into g (the same in every run) */
    const uint8_t *p = (const uint8_t *)&flat;
    uint64_t one = 0xcbf29ce484222325ull;

    memcpy(&flat, &g_saved, sizeof flat);
    ptr_to_offset(&flat.chain_head, 1);
    ptr_to_offset(&flat.chain_tail, 1);
    ptr_to_offset(flat.free_pool, sizeof flat.free_pool / sizeof flat.free_pool[0]);
    ptr_to_offset(flat.free_pool_b, sizeof flat.free_pool_b / sizeof flat.free_pool_b[0]);
    ptr_to_offset(&flat.draw_list[0][0], sizeof flat.draw_list / sizeof flat.draw_list[0][0]);
    for (unsigned i = 0; i < ACTOR_RECORDS; i++) {
        ptr_to_offset(&flat.actors[i].next, 1);
        if (flat.actors[i].code)        /* its code by its id in the code table, not its address (the same in every build) */
            flat.actors[i].code = (int (*)(struct Actor *))(uintptr_t)actor_code_id(flat.actors[i].code);
    }
    for (size_t i = 0; i < sizeof flat; i++)
        one = (one ^ p[i]) * 0x100000001b3ull;
    if (parts)
        fprintf(stderr, " g=%016llx", (unsigned long long)one);
    h = (h ^ one) * 0x100000001b3ull;
    for (unsigned k = 0; k < kept_count; k++) {
        if (kept[k].owned)
            continue;
        one = 0xcbf29ce484222325ull;
        p = kept_saved[k];
        for (size_t i = 0; i < kept_used(k); i++)
            one = (one ^ p[i]) * 0x100000001b3ull;
        if (parts)
            fprintf(stderr, " k%u=%016llx", k, (unsigned long long)one);
        h = (h ^ one) * 0x100000001b3ull;
    }
    return h;
}

/* g and the kept parts as between_save left them, and the steps' state; the writes the ahead step held for the engine
   are dropped, and those of the real world it sent are taken off the held (FRAMERATE.md 9.4, R4 with runahead) */
void between_restore(void)
{
    memcpy(&g, &g_saved, sizeof g);
    for (unsigned i = 0; i < kept_count; i++) {
        if (kept_saved_bytes[i] != kept[i].bytes) {
            fprintf(stderr, "between: a kept part changed size while the game ran ahead\n");
            exit(2);
        }
        memcpy(kept[i].live, kept_saved[i], kept[i].bytes);
    }
    steps_restore();
}

/* ---- the update and the picture ---- */

void between_update_begin(void)
{
    static int started;

    if (!started) {             /* init's world is the newest until the first update ends */
        started = 1;
        no_steps = getenv("ALADDIN_DEV_NO_STEPS") != NULL;
        memcpy(g_now, &g, sizeof g);
        for (unsigned i = 0; i < kept_count; i++)
            memcpy(kept[i].now, kept[i].live, kept[i].bytes);
        tracks_start();
    }
    in_update = 1;
}

/* ALADDIN_DEV_STEPS=FILE: a line an update, for measuring how effects step: the update, level, brightness, play_wait,
   a hash of the window edges, a hash of the places (the actors' and the layers'), whether the world stepped, and the
   engine writes still held */
static void steps_log(int step)
{
    static FILE *f;
    static int known;
    uint32_t h = 2166136261u;

    if (!known) {
        const char *v = getenv("ALADDIN_DEV_STEPS");

        known = 1;
        if (v && *v)
            f = fopen(v, "w");
    }
    if (!f)
        return;
    for (int i = 0; i < ACTOR_RECORDS; i++) {
        h = (h ^ g.actors[i].x) * 16777619u;
        h = (h ^ g.actors[i].y) * 16777619u;
    }
    for (int i = 0; i < 3; i++) {
        h = (h ^ g.bg_x[i]) * 16777619u;
        h = (h ^ g.bg_y[i]) * 16777619u;
    }
    {
        uint32_t m = 2166136261u;

        for (int i = 0; i < 4; i++)
            m = (m ^ (uint16_t)g.m7_matrix[i]) * 16777619u;
        m = (m ^ g.m7_centre_x) * 16777619u;
        m = (m ^ g.m7_centre_y) * 16777619u;
        fprintf(f, "%llu %u %u %u %08x %08x %d %zu %u %08x %08x\n", (unsigned long long)nshvc_updates(), (unsigned)g.level,
                (unsigned)g.brightness, (unsigned)g.play_wait, video_lines_windows_hash(), h, step, held_count,
                (unsigned)g.mode, m, video_lines_colour_hash());
    }
}

void between_update_end(void)
{
    int step = 1;

    video_update_end();         /* what video holds to the update's end (Mode 7's art) */
    updates++;
    /* the world steps every update, but in the chain scene's slow motion only when the play loop turns */
    if (play_turned) {
        last_turn = updates;
        slow = !no_steps && g.play_wait > 1 ? g.play_wait : 0;
    } else if (slow && updates - last_turn < slow) {
        step = 0;
    } else {
        slow = 0;
    }
    if (step) {
        uint64_t gap = updates - world_at;

        world_steps = play_turned && slow && gap <= slow ? (unsigned)gap : 1;
        world_at = updates;
        /* was <- now, now <- the live world: the two buffers' roles swapped, the world copied into the older */
        swap_state(&g_was, &g_now);
        memcpy(g_now, &g, sizeof g);
        for (unsigned i = 0; i < kept_count; i++) {
            swap_ptr(&kept[i].was, &kept[i].now);
            memcpy(kept[i].now, kept[i].live, kept[i].bytes);
        }
        /* the engine's art is the world "was" names: the writes made up to the step before this one */
        write_held(held_to_step);
        held_to_step = held_count;
        have_was = 1;
    }
    play_turned = 0;
    tracks_step();
    steps_log(step);
    in_update = 0;
}

/* ALADDIN_DEV_BETWEEN_CHECK=1: before each picture, the easing checked at 1 and 0.5 of the way from "was" to the newest
   (scroll.c, video.c); the counts printed at the end */
static unsigned check_n[2], check_wrong[2];

static void check_report(void)
{
    fprintf(stderr, "between check: at 1, %u places, %u wrong; at 0.5, %u places, %u wrong\n", check_n[0], check_wrong[0],
            check_n[1], check_wrong[1]);
}

static void check(void)
{
    static int known, on;
    static const float at[2] = { 1.0f, 0.5f };

    if (!known) {
        known = 1;
        on = getenv("ALADDIN_DEV_BETWEEN_CHECK") != NULL;
        if (on)
            atexit(check_report);
    }
    if (!on)
        return;
    for (int k = 0; k < 2; k++) {
        amount = at[k];
        enter_was();
        drawing = 1;
        video_scroll_check(at[k], &check_n[k], &check_wrong[k]);
        video_sprites_check(at[k], &check_n[k], &check_wrong[k]);
        drawing = 0;
        leave_was();
    }
}

/*
 * ALADDIN_DEV_STEP_CHECK=FILE: the tracks checked across pictures. Before each picture, a sample of each track's eased
 * value at between 1 is kept, and the next update's at between 0 compared with it: the same, but where a step came
 * sooner than the updates its track was eased over (counted apart). The samples: the world's (the player's place and
 * BG1's, eased in 256ths), the brightness (in 256ths of a level), the windows (lines.c's hash of the eased edges). Each
 * update's samples at between 0, 0.25, 0.5 and 0.75 are written to FILE, a line an update: the update, the world's
 * steps, the brightness's, the windows', then the player's x, the brightness, the windows' hash and Mode 7's first
 * scale in 256ths (-1 outside Mode 7) at each. Mode 7's matrix, centre and scales are compared too, where the world
 * shows Mode 7 at both. The counts go to stderr at the end.
 */
#define WIN_SAMPLE (4 + 2 * 224)

typedef struct Sample {
    int64_t px, py, bx, by;
    uint32_t bright, win;               /* win: a hash of the window edges, for the file */
    int mode7;                          /* the world shows Mode 7 */
    int16_t m7[6];                      /* Mode 7's matrix and centre */
    int32_t m7_scale[4];
    uint32_t edges[WIN_SAMPLE];
    uint8_t far[WIN_SAMPLE];
} Sample;

static uint64_t step_counts[4][3];  /* world, brightness, windows, Mode 7: checked, jumps, jumps after an early step */

static void step_report(void)
{
    static const char *name[4] = { "world", "brightness", "windows", "mode 7" };

    for (int k = 0; k < 4; k++)
        fprintf(stderr, "step check: %s, %llu pictures, %llu jump, %llu jump after an early step\n", name[k],
                (unsigned long long)step_counts[k][0], (unsigned long long)step_counts[k][1],
                (unsigned long long)step_counts[k][2]);
}

static Sample sample_at(float b)
{
    static Sample s;
    float keep = amount, keep_b = between_drawn;

    between_drawn = b;
    amount = track_amount(world_at, world_steps, b);
    drawing = 1;
    s.px = between_ease_fx(g_was->actors[0].x, g_now->actors[0].x, 24, (int64_t)1 << 30);     /* 24 bits: his x wraps there, left of a level's start */
    s.py = between_ease_fx(g_was->actors[0].y, g_now->actors[0].y, 32, (int64_t)1 << 30);
    s.bx = between_ease_fx(g_was->bg_x[0], g_now->bg_x[0], 32, (int64_t)1 << 30);
    s.by = between_ease_fx(g_was->bg_y[0], g_now->bg_y[0], 32, (int64_t)1 << 30);
    enter_was();
    s.bright = between_brightness();
    s.mode7 = g.mode == 7;
    between_mode7(s.m7, s.m7 + 4, s.m7_scale);
    video_lines_windows_sample(s.edges, s.far);
    s.win = 2166136261u;
    for (int i = 0; i < WIN_SAMPLE; i++)
        s.win = (s.win ^ s.edges[i]) * 16777619u;
    leave_was();
    drawing = 0;
    amount = keep;
    between_drawn = keep_b;
    return s;
}

static void step_check(void)
{
    static FILE *f;
    static int known, have_last;
    static Sample last;
    static uint64_t last_u, prev_at[4];
    static unsigned prev_steps[4];
    static Sample q[4];

    if (!known) {
        const char *v = getenv("ALADDIN_DEV_STEP_CHECK");

        known = 1;
        if (v && *v) {
            f = fopen(v, "w");
            atexit(step_report);
        }
    }
    if (!f)
        return;
    for (int k = 0; k < 4; k++)
        q[k] = sample_at(0.25f * (float)k);
    if (have_last && updates == last_u + 1) {
        uint64_t at[4] = { world_at, bright_at, win_at, m7_matrix.at > m7_scale.at ? m7_matrix.at : m7_scale.at };
        int jump[4] = { q[0].px != last.px || q[0].py != last.py || q[0].bx != last.bx || q[0].by != last.by,
                        q[0].bright != last.bright, 0,
                        q[0].mode7 && last.mode7 && (memcmp(q[0].m7, last.m7, sizeof last.m7) ||
                                                     memcmp(q[0].m7_scale, last.m7_scale, sizeof last.m7_scale)) };

        /* the windows: a line that differs, but not one whose step was too far to ease (it shows when its step ends) nor
           one the channel starts or stops setting (a switch: the window effect starting or ending) */
        for (int i = 0; i < WIN_SAMPLE; i++)
            if (q[0].edges[i] != last.edges[i] && !last.far[i] && q[0].edges[i] != 0xFFFFFFFFu && last.edges[i] != 0xFFFFFFFFu)
                jump[2] = 1;

        for (int k = 0; k < 4; k++) {
            /* a track whose newest step is this update, sooner than the updates it was eased over, may jump */
            int early = at[k] == updates && prev_steps[k] && updates - prev_at[k] < prev_steps[k];

            step_counts[k][0]++;
            if (!jump[k])
                continue;
            step_counts[k][early ? 2 : 1]++;
            if (!early) {
                static int shown;

                if (shown++ < 20)
                    fprintf(stderr, "step check: %s jumps at update %llu\n",
                            k == 0 ? "world" : k == 1 ? "brightness" : k == 2 ? "windows" : "mode 7",
                            (unsigned long long)updates);
            }
        }
    }
    prev_at[0] = world_at, prev_steps[0] = world_steps;
    prev_at[1] = bright_at, prev_steps[1] = bright_steps;
    prev_at[2] = win_at, prev_steps[2] = win_steps;
    prev_at[3] = 0, prev_steps[3] = 0;     /* Mode 7's steps start where the pictures had got to: none is early */
    fprintf(f, "%llu %u %u %u", (unsigned long long)updates, world_steps, bright_steps, win_steps);
    for (int k = 0; k < 4; k++)
        fprintf(f, " %lld %u %08x %d", (long long)q[k].px, q[k].bright, q[k].win, q[k].mode7 ? q[k].m7_scale[0] : -1);
    fprintf(f, "\n");
    last = sample_at(1.0f);
    have_last = 1;
    last_u = updates;
}

/* ALADDIN_DEV_DRAW_LOG=FILE: a line a picture: the updates ended, its between and the clock in microseconds (for the
   windowed run's check: no picture repeated or skipped against between) */
static void draw_log(float between)
{
    static FILE *f;
    static int known;
    struct timespec ts;

    if (!known) {
        const char *v = getenv("ALADDIN_DEV_DRAW_LOG");

        known = 1;
        if (v && *v)
            f = fopen(v, "w");
    }
    if (!f)
        return;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    fprintf(f, "%llu %.4f %lld\n", (unsigned long long)updates, (double)between,
            (long long)ts.tv_sec * 1000000 + ts.tv_nsec / 1000);
}

void between_draw(float between)
{
    draw_log(between);
    if (!have_was) {            /* before the first update: init's world, written at once */
        video_draw();
        return;
    }
    check();
    step_check();
    {   /* ALADDIN_DEV_BETWEEN_AT=F: every picture at between F (the developer's: pictures between updates headless) */
        static int known;
        static float at = -1;

        if (!known) {
            const char *v = getenv("ALADDIN_DEV_BETWEEN_AT");

            known = 1;
            if (v && *v)
                at = strtof(v, NULL);
        }
        if (at >= 0)
            between = at;
    }
    between_drawn = between < 0 ? 0 : between > 1 ? 1 : between;
    amount = track_amount(world_at, world_steps, between_drawn);
    enter_was();
    drawing = 1;
    video_draw();
    drawing = 0;
    leave_was();
}

/* ---- the snapshot's engine art and picture (system/snapshot.c) ---- */

/* The art as bytes: a count, then each shadowed object (name, kind, unit, units, bytes), then the palette's entries. */
size_t between_art_size(void)
{
    size_t n = 4;

    for (unsigned i = 0; i < shadow_count; i++)
        n += 24 + 12 + (size_t)shadows[i].units * shadows[i].unit;
    return n + 4 + sizeof palette_shadow;
}

static uint8_t *put32(uint8_t *o, uint32_t v)
{
    o[0] = (uint8_t)v; o[1] = (uint8_t)(v >> 8); o[2] = (uint8_t)(v >> 16); o[3] = (uint8_t)(v >> 24);
    return o + 4;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

size_t between_art_save(uint8_t *out)
{
    uint8_t *o = put32(out, shadow_count);

    for (unsigned i = 0; i < shadow_count; i++) {
        const Shadow *s = &shadows[i];
        size_t bytes = (size_t)s->units * s->unit;

        memcpy(o, s->name, 24);
        o = put32(o + 24, s->kind);
        o = put32(o, s->unit);
        o = put32(o, s->units);
        memcpy(o, s->data, bytes);
        o += bytes;
    }
    o = put32(o, PALETTE_ENTRIES);
    for (unsigned i = 0; i < PALETTE_ENTRIES; i++) {
        o[2 * i] = (uint8_t)palette_shadow[i];
        o[2 * i + 1] = (uint8_t)(palette_shadow[i] >> 8);
    }
    return (size_t)(o + 2u * PALETTE_ENTRIES - out);
}

/* the file's entry for a name, or NULL; checks the entry's shape against the shadow (1 when whole) */
static const uint8_t *art_entry(const uint8_t *in, size_t len, const char *name, const Shadow *s, size_t *at_end)
{
    size_t at = 4;
    uint32_t n = len >= 4 ? get32(in) : 0;

    for (uint32_t i = 0; i < n; i++) {
        uint32_t kind, unit, units;
        size_t bytes;

        if (at + 36 > len)
            return NULL;
        kind = get32(in + at + 24);
        unit = get32(in + at + 28);
        units = get32(in + at + 32);
        bytes = (size_t)unit * units;
        if (at + 36 + bytes > len)
            return NULL;
        if (!strncmp((const char *)in + at, name, 24)) {
            if (s && (kind != s->kind || unit != s->unit || units != s->units))
                return NULL;
            if (at_end)
                *at_end = at + 36 + bytes;
            return in + at + 36;
        }
        at += 36 + bytes;
    }
    if (at_end)
        *at_end = at;
    return NULL;
}

/* whether `in` holds every object this process shadows, each of the shape it has, and the palette; the slot sets (as many as the
   view had) may be more or fewer: a set the file lacks is zeroed, one only the file has is made by the view it brings */
int between_art_check(const uint8_t *in, size_t len)
{
    size_t end = 0;

    if (len < 4)
        return 0;
    for (unsigned i = 0; i < shadow_count; i++)
        if (strncmp(shadows[i].name, "slot_set.", 9) && !art_entry(in, len, shadows[i].name, &shadows[i], NULL))
            return 0;
    art_entry(in, len, "", NULL, &end);
    return end + 4 + 2u * PALETTE_ENTRIES <= len && get32(in + end) == PALETTE_ENTRIES;
}

/* the art put back whole: every shadowed object written from the file's bytes, the palette up to `palette_entries` */
void between_art_load(const uint8_t *in, size_t len, unsigned palette_entries)
{
    size_t end = 0;

    for (unsigned i = 0; i < shadow_count; i++) {
        Shadow *s = &shadows[i];
        const uint8_t *from = art_entry(in, len, s->name, s, NULL);

        if (from)
            memcpy(s->data, from, (size_t)s->units * s->unit);
        else
            memset(s->data, 0, (size_t)s->units * s->unit);
        if (s->kind == SH_TILES)
            nshvc_tiles_write((nshvc_tiles){ s->id }, 0, s->data, s->units, NSHVC_TILES_PLANAR);
        else
            nshvc_map_write_snes((nshvc_map){ s->id }, 0, 0, s->w, s->units / s->w, (const uint16_t *)(const void *)s->data);
    }
    art_entry(in, len, "", NULL, &end);
    for (unsigned i = 0; i < PALETTE_ENTRIES; i++)
        palette_shadow[i] = (uint16_t)(in[end + 4 + 2 * i] | in[end + 5 + 2 * i] << 8);
    if (palette_entries > PALETTE_ENTRIES)
        palette_entries = PALETTE_ENTRIES;
    nshvc_palette_write(0, palette_entries < 256 ? palette_entries : 256, palette_shadow);
    if (palette_entries > 256)
        nshvc_palette_write(256, palette_entries - 256, palette_shadow + 256);
}

/* After a load: the live world is the world's newest and its step before, nothing is held for the engine (the load wrote its art
   itself), and every track (the brightness, the windows, Mode 7, the slow motion) is at rest on it: the picture shows the
   loaded world from its first picture, and an effect that was between two steps shows its newest value (FRAMERATE.md 10.2) */
void between_rebase(void)
{
    held_count = 0;
    held_to_step = 0;
    hold_used = 0;
    memcpy(g_was, &g, sizeof g);
    memcpy(g_now, &g, sizeof g);
    for (unsigned i = 0; i < kept_count; i++) {
        memcpy(kept[i].was, kept[i].live, kept[i].bytes);
        memcpy(kept[i].now, kept[i].live, kept[i].bytes);
    }
    world_at = updates;
    world_steps = 1;
    play_turned = 0;
    last_turn = updates;
    slow = 0;
    have_was = 1;
    in_update = 0;
    if (win_prev)
        tracks_start();
}

/* the layout of what this file keeps, folded into a hash: the kept parts and the shadows */
uint64_t between_layout(uint64_t h)
{
#define FOLD(v) h = (h ^ (uint64_t)(v)) * 0x100000001b3ull
    for (unsigned i = 0; i < kept_count; i++) {
        for (const char *c = kept[i].name; *c; c++)
            FOLD((uint8_t)*c);
        FOLD(kept[i].owned);
        FOLD(kept[i].count ? kept[i].elem : kept[i].bytes);
    }
    for (unsigned i = 0; i < shadow_count; i++) {
        if (!strncmp(shadows[i].name, "slot_set.", 9))
            continue;                   /* how many there are follows the view */
        for (const char *c = shadows[i].name; *c; c++)
            FOLD((uint8_t)*c);
        FOLD(shadows[i].kind);
        FOLD(shadows[i].unit);
        FOLD(shadows[i].units);
    }
    FOLD(PALETTE_ENTRIES);
#undef FOLD
    return h;
}
