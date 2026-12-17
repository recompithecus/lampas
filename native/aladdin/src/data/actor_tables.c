
/*
 * actor_tables.c: the tables the actors read (actor_tables.h), decoded once at load (actor_tables_decode).
 *
 * The figures of the opening story read their tables in bank $80: the
 * decomp's comments on kinds $95 and $96 say the data bank is $84, but the
 * code reads through whatever bank its caller left, and the attract play's
 * trace (build/aladdin/box/attract, read with tools/aladdin/codemap.py)
 * read $80:D8B6-$80:D8FD and none of $84:D8B6-$84:D8FD.
 */
#include <stdio.h>

#include <stdlib.h>

#include "data/actor_tables.h"
#include "data/pool.h"
#include "data/store.h"

#include "video/view.h"

#define PLACEMENT_LEVELS 256

/* ---- vectors: by direction set, its first vector (a word at $BBB9 in the
   data bank: $80, as every task runs and no caller of the vector routines
   changes it); per vector, six tables of a byte in bank $82, $409 apart:
   x fraction, pixels low, high; y fraction, pixels low, high ---- */

#define VECTORS 0x409               /* each of the six tables' length */

/* ---- creating: by kind its set-up class ($82:B000) and its graphics'
   length (a word at $82:AC18 by kind, an offset from $82:AC58 to a word
   whose low 14 bits it is); by slot the sprite attributes ($82:AC06); by
   level's low byte its escort ($80:B79E) ---- */

static uint8_t setup_classes[256];

static uint16_t graphics_bytes[256];

static uint16_t slot_looks[256];

static uint8_t escorts[256];

uint8_t kind_setup_class(uint8_t kind) { return setup_classes[kind]; }

uint16_t kind_graphics_bytes(uint8_t kind) { return graphics_bytes[kind]; }

uint16_t palette_slot_look(uint8_t slot) { return slot_looks[slot]; }

uint8_t level_escort(uint16_t level) { return escorts[level & 0xFF]; }

static uint16_t spawn_x_table[256], spawn_y_table[256];

static ViewBox view_boxes[256];

/* ---- spawning and view ---- */

uint16_t spawn_offset_x(uint8_t at) { return spawn_x_table[at]; }

uint16_t spawn_offset_y(uint8_t at) { return spawn_y_table[at]; }

ViewBox view_box(uint8_t at)
{
    ViewBox b = view_boxes[at];

    /* the box grows with the view: each side by dx across, dy down */
    b.x_off = (uint16_t)(b.x_off + view.dx);
    b.x_span = (uint16_t)(b.x_span + 2 * view.dx);
    b.y_off = (uint16_t)(b.y_off + view.dy);
    b.y_span = (uint16_t)(b.y_span + 2 * view.dy);
    return b;
}

/* the original's box, not grown with the view: ActorsInView's on_screen */
ViewBox view_box_screen(uint8_t at)
{
    return view_boxes[at];
}


static struct {
    uint32_t count;
    Placement *list;
} placements[PLACEMENT_LEVELS];

unsigned placement_count(uint16_t level)
{
    return level < PLACEMENT_LEVELS ? placements[level].count : 0;
}

Placement placement_at(uint16_t level, unsigned n)
{
    if (level < PLACEMENT_LEVELS && n < placements[level].count)
        return placements[level].list[n];
    return (Placement){0};             /* past the list (no caller does this) */
}

/* ---- animation: each kind's set ($81:EF6F); per set, its picture list
   (at $A6:8000 3 bytes: an offset less $8000, then a bank past $A6) and its
   table (at $A5:C000 a word, its offset from $C000), each a count word and
   then the data. The lists stay in the loaded image; the decoder keeps a
   pointer to each and its length ---- */

static uint8_t anim_sets[256];

static uint32_t set_pictures[256], set_tables[256];   /* each list's and table's place in the pool */

static uint16_t set_picture_bytes[256], set_table_words[256];

uint8_t kind_anim_set(uint8_t kind) { return anim_sets[kind]; }

const uint8_t *anim_set_pictures(uint8_t set, uint16_t *bytes)
{
    *bytes = set_picture_bytes[set];
    return pool_ptr(set_pictures[set]);
}

const uint8_t *anim_set_table(uint8_t set, uint16_t *words)
{
    *words = set_table_words[set];
    return pool_ptr(set_tables[set]);
}

static uint16_t vector_firsts[256];

static uint32_t vectors_x[VECTORS], vectors_y[VECTORS];

/* ---- the story figures: kind $95's frames a step of part 8 ($80:D8F6);
   its hop sets ($80:D8B6 on: by set its pose, delay and count, then by set
   a pair each for the rise and the fall, frames and speed); kind $96's
   first wait by its +$07 ($80:D8FC). Every byte argument is decoded ---- */

static uint8_t k95_flights[256], k96_waits[256];

static Kind95Hops k95_hop_sets[256];

static uint32_t speed_x_table[256], speed_y_table[256], speed_triple_table[256];

static MotionPreset motion_presets[256];

uint32_t speed_x_entry(uint8_t at) { return speed_x_table[at]; }

uint32_t speed_y_entry(uint8_t at) { return speed_y_table[at]; }

uint32_t speed_triple(uint8_t at) { return speed_triple_table[at]; }

MotionPreset motion_preset(uint8_t p) { return motion_presets[p]; }

uint8_t k95_flight_frames(uint8_t step) { return k95_flights[step]; }

Kind95Hops k95_hops(uint8_t set) { return k95_hop_sets[set]; }

uint8_t k96_first_wait(uint8_t variant) { return k96_waits[variant]; }

uint16_t vector_set_first(uint8_t at) { return vector_firsts[at]; }

uint32_t vector_x(uint16_t v) { return v < VECTORS ? vectors_x[v] : 0; }

uint32_t vector_y(uint16_t v) { return v < VECTORS ? vectors_y[v] : 0; }

/* this file's section of game.dat (store.h) */
void actor_tables_store(Store *s)
{
    STORE(s, setup_classes);
    STORE(s, graphics_bytes);
    STORE(s, slot_looks);
    STORE(s, escorts);
    STORE(s, spawn_x_table);
    STORE(s, spawn_y_table);
    STORE(s, view_boxes);
    STORE(s, anim_sets);
    STORE(s, set_pictures);
    STORE(s, set_tables);
    STORE(s, set_picture_bytes);
    STORE(s, set_table_words);
    STORE(s, vector_firsts);
    STORE(s, vectors_x);
    STORE(s, vectors_y);
    STORE(s, k95_flights);
    STORE(s, k96_waits);
    STORE(s, k95_hop_sets);
    STORE(s, speed_x_table);
    STORE(s, speed_y_table);
    STORE(s, speed_triple_table);
    STORE(s, motion_presets);
    for (unsigned level = 0; level < PLACEMENT_LEVELS; level++)
        store_list(s, &placements[level].list, sizeof(Placement), &placements[level].count);
}
