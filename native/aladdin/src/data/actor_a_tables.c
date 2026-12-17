
/*
 * actor_a_tables.c: the tables the actors' shared routines read
 * (actor_a_tables.h), decoded once at load (actor_a_tables_decode).
 *
 * Almost all of them are bank $80's, read in the data bank the actor code
 * runs with. A reader's argument is the original's index (an entry number
 * or a byte offset into the table); every value a byte can hold is decoded,
 * so an index past a table's end gives the bytes after it, as the
 * original's read did.
 */
#include "data/actor_a_tables.h"
#include "data/pool.h"
#include "data/store.h"

#include "video/view.h"

/* ---- 81:A73D ActorMoveAlong's direction table: the six vector tables of
   bank $82 (as the record names it), from vector $01B6. Directions 0 to
   DIRECTIONS - 1 lie in the tables and are decoded; one past them (no
   caller has one) reads on into the next table's bytes, as the original's
   did ---- */
#define DIRECTION_FIRST 0x01B6

#define DIRECTIONS (0x409 - DIRECTION_FIRST)

static HitBox hit_boxes[256], near_boxes[256], second_pool_boxes[256], solid_boxes[256];

static uint16_t near_spans_x[256], near_spans_y[256];

static FrontBox front_boxes[256];

static uint8_t directions_by_band[256], directions_by_step[256];

static Zone zones[256];

static RingStep ring_steps[256];

/* ---- the child sorts FlagDropMaybe and FlagDropAlways pick by chance
   ($80:D31E and $80:D33E, 32 bytes each) ---- */
static uint8_t drop_sorts_maybe[32], drop_sorts_always[32];

/* ---- steps by frame or facing: ActorYByFrame47's ($80:D1CE), 5 pixels
   ahead ($80:D176), ActorYByFrame's ($80:D673) ---- */
static uint16_t frame_y_steps[256], aheads_5[256], frame_y_steps_83[256];

/* ---- A5:EA93 ActorSpeedXFromA5, A5:EAA3 ActorSpeedYFromA5 (written by
   n5-kinds-d for the demo's guard; the guard runs them with the data bank
   $80: at $A5 the same offsets are other data): $80:CFB7, $80:CFCF ---- */
static uint32_t a5_speeds_x[256], a5_speeds_y[256];

/* ---- the spots A5:EB1E ActorPlaceAtSpot puts an actor at ($80:D02C) ---- */
static uint16_t a5_spots_x[256], a5_spots_y[256];

/* ---- the reach and hop tables of 83:FCA5 and 83:FD2C: the traces read
   $80:D9B0-D9B4 and $80:D9BF-D9E7 as data; the same offsets in banks $81
   and $83 are code ---- */
static ReachEntry reach_entries[256];

static HopEntry hop_entries[256];

/* ---- 84:8F3C ActorClampAboveFloor's clearance ($80:D7C4) ---- */
static uint16_t floor_clearance_word;

static DirectionStep direction_steps[DIRECTIONS];

/* ---- the by-$40 tables (84:8A48 ActorAnimBy40, 84:8D8F ActorStartBy40) and 84:8CD2's: read in
   the data bank $80 the actor code runs with (the traces read $80:D714-D723, $80:D6EB-D70A,
   $80:D70B-D713 and $80:D6B9-D6BA as data; the same bytes in $81 and $83 are code, and
   $84:D6EB-D70A are never read) ---- */
static uint8_t anims_by_40[256], start_by_40_bytes[256], parities[256];

static uint16_t start_by_40_words[256];

/* ---- probe lists: the shots' ($80:C9FF), kind $3C's ($80:D282, which the
   map's tests read in the data bank $80) and kind $7D's ($80:D820) ---- */
static DataRef shot_probe_list, k3c_probe_list, k7d_probe_list;

/* ---- kinds $7D, $88, $89: read in the data bank $80 the actor loop leaves (the traces read all of these at $80:; the
   record's comments say DB = $84, as for kinds $95 and $96): kind $7D's heights ($80:D7D2), the risers' steps up and
   down ($80:D7BE, $80:D7C1), kind $89's priority by side ($80:D7C8) ---- */
static uint16_t k7d_heights[256];

static uint8_t risers_up[256], risers_down[256], k89_priorities[256];

/* ---- the grabber's shake (83:C763): by step an offset ($80:D2CA) to its
   word ($80:D2D3 on); the traces read both as data ---- */
static int16_t grabber_shakes[256];

/* ---- kind $6E (83:F049): the traces read these in the data bank $80: its
   spawns ($80:D687), motions ($80:D69C), pairs ($80:D69F), frames
   ($80:D67B) and touch offsets ($80:D6AB) ---- */
static K6ESpawn k6e_spawns[256];

static uint8_t k6e_motions[256], k6e_pairs[256], k6e_frames[256];

static uint16_t k6e_touch_dxs[256];

/* ---- kinds $7C and $A3 (84:9044, 84:8349): the traces read $80:D7CA-D7D1 and $80:D507-D50C as data: the
   backdrop's step by facing (two words), kind $A3's animation and step by +$07 ---- */
static uint32_t backdrop_steps[2];

static uint8_t ka3_anims[256];

static int16_t ka3_steps[256];

/* the player-proximity wakes (a trigger): the original's distances, whatever the view */
HitBox near_box(uint8_t at) { return near_boxes[at]; }

uint16_t near_span_x(uint8_t at) { return near_spans_x[at]; }

uint16_t near_span_y(uint8_t at) { return near_spans_y[at]; }

FrontBox front_box(uint8_t at) { return front_boxes[at]; }

uint8_t direction_by_band(uint8_t i) { return directions_by_band[i]; }

uint8_t direction_by_step(uint8_t i) { return directions_by_step[i]; }

HitBox second_pool_box(uint8_t n) { return second_pool_boxes[n]; }

Zone zone_at(uint8_t at) { return zones[at]; }

DataRef shot_probes(void) { return shot_probe_list; }

RingStep ring_step(uint8_t at) { return ring_steps[at]; }

uint8_t drop_sort_maybe(uint8_t chance) { return drop_sorts_maybe[chance & 0x1F]; }

uint8_t drop_sort_always(uint8_t chance) { return drop_sorts_always[chance & 0x1F]; }

HitBox solid_box(uint8_t at) { return solid_boxes[at]; }

uint16_t frame_y_step(uint8_t frame) { return frame_y_steps[frame]; }

uint16_t ahead_5(uint8_t facing) { return aheads_5[facing]; }

uint32_t a5_speed_x(uint8_t at) { return a5_speeds_x[at]; }

uint32_t a5_speed_y(uint8_t at) { return a5_speeds_y[at]; }

ReachEntry reach_entry(uint8_t at) { return reach_entries[at]; }

HopEntry hop_entry(uint8_t at) { return hop_entries[at]; }

uint16_t frame_y_step_83(uint8_t frame) { return frame_y_steps_83[frame]; }

uint16_t floor_clearance(void) { return floor_clearance_word; }

DirectionStep direction_step(uint16_t direction)
{
    return direction < DIRECTIONS ? direction_steps[direction] : (DirectionStep){0};
}

uint16_t a5_spot_x(uint8_t spot) { return a5_spots_x[spot]; }

uint16_t a5_spot_y(uint8_t spot) { return a5_spots_y[spot]; }

uint8_t anim_by_40(uint8_t index) { return anims_by_40[index]; }

uint16_t start_by_40_word(uint8_t index) { return start_by_40_words[index]; }

uint8_t start_by_40_byte(uint8_t index) { return start_by_40_bytes[index]; }

uint8_t parity_bits(uint8_t parity) { return parities[parity]; }

DataRef k3c_probes(void) { return k3c_probe_list; }

DataRef k7d_probes(void) { return k7d_probe_list; }

uint16_t k7d_height(uint8_t spot) { return k7d_heights[spot]; }

uint8_t riser_up(uint8_t course) { return risers_up[course]; }

uint8_t riser_down(uint8_t course) { return risers_down[course]; }

uint8_t k89_priority(uint8_t side) { return k89_priorities[side]; }

int16_t grabber_shake(uint8_t step) { return grabber_shakes[step]; }

K6ESpawn k6e_spawn(uint8_t at) { return k6e_spawns[at]; }

uint8_t k6e_motion(uint8_t byte07) { return k6e_motions[byte07]; }

uint8_t k6e_pair(uint8_t at) { return k6e_pairs[at]; }

uint8_t k6e_frame(uint8_t at) { return k6e_frames[at]; }

uint16_t k6e_touch_dx(uint8_t byte07) { return k6e_touch_dxs[byte07]; }

uint32_t backdrop_step(uint8_t facing) { return backdrop_steps[facing & 1]; }

uint8_t ka3_anim(uint8_t byte07) { return ka3_anims[byte07]; }

int16_t ka3_step(uint8_t byte07) { return ka3_steps[byte07]; }


/* ---- boxes and directions: the range boxes ($80:CE73, 8 bytes a box),
   the kinds' hit boxes ($80:C29A, by kind), the player-proximity boxes and
   spans ($80:BC43, $80:BC7B, $80:BC85), the boxes in front of an actor
   ($80:BC8F), the direction by band and by step ($80:BBE3, $80:BC03), the
   second pool's boxes ($80:C580), the zones ($80:BDA6), the ring's steps
   ($80:D36E) and the solid actors' boxes ($80:BD66) ---- */
static ViewBox range_boxes[256];

ViewBox range_box(uint8_t at)
{
    ViewBox b = range_boxes[at];

    /* the box grows with the view: each side by dx across, dy down */
    b.x_off = (uint16_t)(b.x_off + view.dx);
    b.x_span = (uint16_t)(b.x_span + 2 * view.dx);
    b.y_off = (uint16_t)(b.y_off + view.dy);
    b.y_span = (uint16_t)(b.y_span + 2 * view.dy);
    return b;
}

HitBox hit_box(uint8_t kind) { return hit_boxes[kind]; }

/* this file's section of game.dat (store.h) */
void actor_a_tables_store(Store *s)
{
    STORE(s, hit_boxes);
    STORE(s, near_boxes);
    STORE(s, second_pool_boxes);
    STORE(s, solid_boxes);
    STORE(s, near_spans_x);
    STORE(s, near_spans_y);
    STORE(s, front_boxes);
    STORE(s, directions_by_band);
    STORE(s, directions_by_step);
    STORE(s, zones);
    STORE(s, ring_steps);
    STORE(s, drop_sorts_maybe);
    STORE(s, drop_sorts_always);
    STORE(s, frame_y_steps);
    STORE(s, aheads_5);
    STORE(s, frame_y_steps_83);
    STORE(s, a5_speeds_x);
    STORE(s, a5_speeds_y);
    STORE(s, a5_spots_x);
    STORE(s, a5_spots_y);
    STORE(s, reach_entries);
    STORE(s, hop_entries);
    STORE(s, floor_clearance_word);
    STORE(s, direction_steps);
    STORE(s, anims_by_40);
    STORE(s, start_by_40_bytes);
    STORE(s, parities);
    STORE(s, start_by_40_words);
    STORE(s, shot_probe_list);
    STORE(s, k3c_probe_list);
    STORE(s, k7d_probe_list);
    STORE(s, k7d_heights);
    STORE(s, risers_up);
    STORE(s, risers_down);
    STORE(s, k89_priorities);
    STORE(s, grabber_shakes);
    STORE(s, k6e_spawns);
    STORE(s, k6e_motions);
    STORE(s, k6e_pairs);
    STORE(s, k6e_frames);
    STORE(s, k6e_touch_dxs);
    STORE(s, backdrop_steps);
    STORE(s, ka3_anims);
    STORE(s, ka3_steps);
    STORE(s, range_boxes);
}
