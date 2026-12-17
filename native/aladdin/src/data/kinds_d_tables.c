
/*
 * kinds_d_tables.c: the tables kinds session D's actor kinds read
 * (kinds_d_tables.h), decoded once from the cartridge (kinds_d_tables_decode,
 * at data_load). All of them are in bank $80, the data bank each routine
 * runs with (the record's comments).
 *
 * A table the game indexes with a byte is decoded for every value a byte can
 * hold, so an index past the table's real entries gives the bytes that
 * follow it, as the original read them.
 */
#include "data/kinds_d_tables.h"
#include "data/pool.h"
#include "data/store.h"

/* kind $47: the platform's boxes, its course's turn zones, its dip's two rates and its two directions' steps */
#define K47_ZONES 256

#define K47_WAYS 2

/* kind $5C: its three paths' places, and on each path, by a point's byte offset (4 bytes a point), the point's x, the
   kind of the child made there and whether it ends the path (its first byte $FF); then its speed limit and step by
   distance */
#define K5C_PATHS 3

/* the probe and picture lists the kinds store in their records */
static DataRef k30_probe_list, k20_probe_list, k20_picture_list, k5c_picture_list, k87_probe_list, k87_child_probe_list,
    k08_probe_list, k08_picture_list, k53_probe_list, k69_probe_list, ka5_probe_list;

/* kind $30: the progress sequences' bits (01 02 04 08 10 20) and the spawn points' first drops ($27 $72 $73) */
static uint8_t k30_mark_bits[256], k30_fall_motions[256];

/* kind $20: by facing times 2 plus an entry's offset, the x of its point ahead (entry 0 11 and -11, entry 4 7 and -7) */
static int16_t k20_ahead[256];

static uint16_t k5c_paths[256];

/* kind $5D: each path's heights' offset, and the heights by offset */
static uint8_t k5d_heights_offsets[256];

static uint16_t k5d_heights[256];

/* kind $87: its shake's move across by step (1, 2, -2) and its children's waits (0, 6, 12, 6, 12 for 1-5) */
static int16_t k87_shake[256];

static uint8_t k87_child_waits[256];

/* kind $08: its look ahead's x and y offsets and its jump's motion preset (read in bank $80: the same offsets in
   bank $A5 are not these tables, its speeds and points there make no sense) */
static uint16_t k08_steps_x[256], k08_steps_y[256];

static uint8_t k08_jump_motions[256];

/* kind $A4: way 2's shake (2, 2, 1, 1, 0, -1, -1, -2, -2 for entries 0-8) */
static uint16_t ka4_shakes[256];

/* kind $53: where it is held by its holder's frame */
static int16_t k53_held_xs[256], k53_held_ys[256];

/* kind $6A: its spawners' pauses */
static uint8_t k6a_pauses[256];

/* kind $A7: its places by $07 */
static uint16_t ka7_places_x[256], ka7_places_y[256];

/* kind $A5: the column's x and the pieces' heights */
static uint16_t ka5_places_x[256];

static uint8_t ka5_heights[256];

static PlatformBox k47_boxes[256];

static uint32_t k47_zone_count;
static uint16_t k47_zones_from[K47_ZONES], k47_zones_to[K47_ZONES];

static uint32_t k47_dip_rates[K47_WAYS];

static uint8_t k47_steps_x[K47_WAYS][3], k47_steps_y[K47_WAYS][3];

/* ---- kind $30 (83:B684 Kind30Start) ---- */

DataRef k30_probes(void) { return k30_probe_list; }

uint8_t k30_level_mark_bit(uint8_t sequence) { return k30_mark_bits[sequence]; }

uint8_t k30_fall_motion(uint8_t spawn_at) { return k30_fall_motions[spawn_at]; }

/* ---- kind $20 (83:97AF Kind20Start, 83:9A15 ActorMapAtOffset) ---- */

DataRef k20_probes(void) { return k20_probe_list; }

DataRef k20_pictures(void) { return k20_picture_list; }

int16_t k20_ahead_x(uint8_t at) { return k20_ahead[at]; }

/* ---- kind $5C (83:E000 Kind5CStart, 83:E13F Kind5CSpeedPick) ---- */

DataRef k5c_pictures(void) { return k5c_picture_list; }

uint16_t k5c_path(uint8_t n) { return k5c_paths[n]; }

/* ---- kind $5D (83:E3CB Kind5DRise) ---- */

uint8_t k5d_heights_at(uint8_t path) { return k5d_heights_offsets[path]; }

uint16_t k5d_height(uint8_t at) { return k5d_heights[at]; }

/* ---- kind $87 (83:F77F Kind87Start) ---- */

DataRef k87_probes(void) { return k87_probe_list; }

DataRef k87_child_probes(void) { return k87_child_probe_list; }

int16_t k87_shake_x(uint8_t step) { return k87_shake[step]; }

uint8_t k87_child_wait(uint8_t n) { return k87_child_waits[n]; }

/* ---- kind $08 (A5:E515 GuardStart, A5:EAE6 GuardStepAhead, A5:F19D GuardLedgeJump) ---- */

DataRef k08_probes(void) { return k08_probe_list; }

DataRef k08_pictures(void) { return k08_picture_list; }

uint16_t k08_step_x(uint8_t at) { return k08_steps_x[at]; }

uint16_t k08_step_y(uint8_t at) { return k08_steps_y[at]; }

uint8_t k08_jump_motion(uint8_t left) { return k08_jump_motions[left]; }

/* ---- kind $A4 (84:AA24 KindA4Start) ---- */

uint16_t ka4_shake(uint8_t entry) { return ka4_shakes[entry]; }

/* ---- kind $53 (83:D566 Kind53Held) ---- */

DataRef k53_probes(void) { return k53_probe_list; }

int16_t k53_held_x(uint8_t frame) { return k53_held_xs[frame]; }

int16_t k53_held_y(uint8_t frame) { return k53_held_ys[frame]; }

/* ---- kind $6A (83:EB5E Kind6AStart) ---- */

uint8_t k6a_pause(uint8_t spawner) { return k6a_pauses[spawner]; }

/* ---- kind $69 (83:E9F7 Kind69Start) ---- */

DataRef k69_probes(void) { return k69_probe_list; }

/* ---- kind $A7 (84:AC66 KindA7Start) ---- */

uint16_t ka7_place_x(uint8_t v07) { return ka7_places_x[v07]; }

uint16_t ka7_place_y(uint8_t v07) { return ka7_places_y[v07]; }

/* ---- kind $A5 (84:AB9C KindA5Start) ---- */

DataRef ka5_probes(void) { return ka5_probe_list; }

uint16_t ka5_place_x(uint8_t n) { return ka5_places_x[n]; }

uint8_t ka5_height(uint8_t n) { return ka5_heights[n]; }

/* ---- kind $47 (83:C96E PlatformCourseStart and its pieces). A zone, rate or
   direction past the decoded ones (no caller asks for one) is read as the
   original read it. ---- */

PlatformBox k47_box(uint8_t box) { return k47_boxes[box]; }

unsigned k47_turn_zones(void) { return k47_zone_count; }

uint16_t k47_turn_from(unsigned zone) { return k47_zones_from[zone % K47_ZONES]; }

uint16_t k47_turn_to(unsigned zone) { return k47_zones_to[zone % K47_ZONES]; }

uint32_t k47_dip_rate(unsigned rising) { return k47_dip_rates[rising % K47_WAYS]; }

void k47_course_step(unsigned direction, uint8_t x[3], uint8_t y[3])
{
    direction %= K47_WAYS;
    for (unsigned i = 0; i < 3; i++) {
        x[i] = k47_steps_x[direction][i];
        y[i] = k47_steps_y[direction][i];
    }
}


static struct {
    uint16_t x[256];
    uint8_t kind[256];
    bool end[256];
} k5c_points[K5C_PATHS];

static uint16_t k5c_speed_limits[256];

static uint8_t k5c_speed_steps[256];

/* the path a record holds: one of the three decoded, or (no caller makes one) -1 */
static int k5c_path_index(uint16_t path)
{
    for (int p = 0; p < K5C_PATHS; p++)
        if (k5c_paths[p] == path)
            return p;
    return -1;
}

uint16_t k5c_path_x(uint16_t path, uint8_t at)
{
    int p = k5c_path_index(path);

    return p >= 0 ? k5c_points[p].x[at] : 0;
}

uint8_t k5c_path_kind(uint16_t path, uint8_t at)
{
    int p = k5c_path_index(path);

    return p >= 0 ? k5c_points[p].kind[at] : 0;
}

bool k5c_path_end(uint16_t path, uint8_t at)
{
    int p = k5c_path_index(path);

    return p < 0 || k5c_points[p].end[at];
}

uint16_t k5c_speed_limit(uint8_t at) { return k5c_speed_limits[at]; }

uint8_t k5c_speed_step(uint8_t at) { return k5c_speed_steps[at]; }

/* this file's section of game.dat (store.h) */
void kinds_d_tables_store(Store *s)
{
    STORE(s, k30_probe_list);
    STORE(s, k20_probe_list);
    STORE(s, k20_picture_list);
    STORE(s, k5c_picture_list);
    STORE(s, k87_probe_list);
    STORE(s, k87_child_probe_list);
    STORE(s, k08_probe_list);
    STORE(s, k08_picture_list);
    STORE(s, k53_probe_list);
    STORE(s, k69_probe_list);
    STORE(s, ka5_probe_list);
    STORE(s, k30_mark_bits);
    STORE(s, k30_fall_motions);
    STORE(s, k20_ahead);
    STORE(s, k5c_paths);
    STORE(s, k5d_heights_offsets);
    STORE(s, k5d_heights);
    STORE(s, k87_shake);
    STORE(s, k87_child_waits);
    STORE(s, k08_steps_x);
    STORE(s, k08_steps_y);
    STORE(s, k08_jump_motions);
    STORE(s, ka4_shakes);
    STORE(s, k53_held_xs);
    STORE(s, k53_held_ys);
    STORE(s, k6a_pauses);
    STORE(s, ka7_places_x);
    STORE(s, ka7_places_y);
    STORE(s, ka5_places_x);
    STORE(s, ka5_heights);
    STORE(s, k47_boxes);
    STORE(s, k47_zone_count);
    STORE(s, k47_zones_from);
    STORE(s, k47_zones_to);
    STORE(s, k47_dip_rates);
    STORE(s, k47_steps_x);
    STORE(s, k47_steps_y);
    STORE(s, k5c_points);
    STORE(s, k5c_speed_limits);
    STORE(s, k5c_speed_steps);
}
