
/*
 * kinds_e_tables.c: the tables kinds E's actors read (kinds_e_tables.h),
 * decoded once from the cartridge (kinds_e_tables_decode, at data_load).
 *
 * All are in bank $80, the data bank the actor loop leaves, as the traces
 * read them (build/aladdin/box/<script>/rommap.bin, through
 * tools/aladdin/codemap.py), not the record's comments where they differ.
 * A table the game indexes with a byte is decoded for every value a byte can
 * hold, so an index past the table's real entries gives the bytes that
 * follow it, as the original read them.
 */
#include "data/kinds_e_tables.h"
#include "data/pool.h"
#include "data/store.h"

/* the chain: the speeds a stream starts with by the actor's flip (words 0
   and 1), the streams by number, the slides' targets in rows 0-7 (each
   row's word the offset of its places), the slides' steps, the followers'
   waits and the sweep's x steps */
#define STREAM_WORDS 2

#define SLIDE_ROWS 8

#define SLIDE_STEPS 1024

/* the picture lists (an actor's +$29). The record says DB = $81 for
   ActorPictureQueue; the traces read $80:8909 on as data and $81:8909 never
   (code only). Those bytes are code the game also reads as data, which
   game.dat leaves out until that is settled (data/NOTES): until then the
   words read 0. */
static DataRef k21_picture_list, k98_picture_list, k5a_picture_list, k8f_picture_list, k73_picture_list;

/* the probe lists (an actor's +$16) */
static DataRef k31_probe_list, k98_probe_list, k54_probe_list, k55_probe_list, k56_probe_list;

/* kind $2E: part 2's offsets beside Aladdin by his frame times 2 */
static uint16_t k2e_beside_xs[256], k2e_beside_ys[256];

/* kind $35: the set gems' bits by the digit's byte offset */
static uint16_t k35_set_bits[256];

/* kind $3B's track: the pixels ahead (x then y, 4 bytes a direction), the
   direction after a turn, and a spot's direction out and turn */
static uint16_t k3b_ahead_xs[256], k3b_ahead_ys[256];

static uint8_t k3b_turns[256], k3b_spot_dirs[256], k3b_spot_turns[256];

/* kind $2A: the leaper's reach, the pacer's speeds and first paces */
static uint8_t k2a_reaches[256], k2a_legs[256];

static uint16_t k2a_speeds[256];

/* kinds $54 and $55: their speeds up and across by +$07 bits 0-1 */
static uint8_t k54_rises[256], k55_acrosses[256];

/* kind $97: its windows (a low and a high word each). No trace reads them
   (no script meets kind $97); bank $80 is the data bank the actor loop runs
   every kind with. */
static uint16_t k97_windows[256];

/* kind $28: its wave, $24 signed bytes */
static uint8_t k28_waves[256];

/* kind $94's sparks: x and y byte pairs */
static uint8_t k94_sparks_x[256], k94_sparks_y[256];

/* kind $A8: its delays; kind $58: its first legs and directions */
static uint8_t k_a8_delays[256], k58_legs[256], k58_directions[256];

/* kind $73: its touch offsets by pose (x then y, 4 bytes a pose) */
static int16_t k73_touch_dxs[256], k73_touch_dys[256];

static uint16_t stream_speeds[256][STREAM_WORDS];

static DataRef stream_refs[256];

/* the paths the streams are: a next run is named by its place here, 0 none */
static uint32_t path_bytes;

static uint8_t *paths;

static uint16_t slide_targets[SLIDE_ROWS][256];

static uint16_t slide_steps[SLIDE_STEPS];

static uint8_t follow_waits[256];

static uint16_t sweep_steps[256];

/* ---- picture lists ---- */

DataRef k21_pictures(void) { return k21_picture_list; }

DataRef k98_pictures(void) { return k98_picture_list; }

DataRef k5a_pictures(void) { return k5a_picture_list; }

DataRef k8f_pictures(void) { return k8f_picture_list; }

/* ---- kind $2E ---- */

uint16_t k2e_beside_x(uint8_t at) { return k2e_beside_xs[at]; }

uint16_t k2e_beside_y(uint8_t at) { return k2e_beside_ys[at]; }

/* ---- kind $35 ---- */

uint16_t k35_set_bit(uint8_t at) { return k35_set_bits[at]; }

/* ---- probe lists ---- */

DataRef k31_probes(void) { return k31_probe_list; }

DataRef k98_probes(void) { return k98_probe_list; }

DataRef k54_probes(void) { return k54_probe_list; }

DataRef k55_probes(void) { return k55_probe_list; }

DataRef k56_probes(void) { return k56_probe_list; }

/* ---- kind $3B's track ---- */

uint16_t k3b_ahead_x(uint8_t at) { return k3b_ahead_xs[at]; }

uint16_t k3b_ahead_y(uint8_t at) { return k3b_ahead_ys[at]; }

uint8_t k3b_turn(uint8_t at) { return k3b_turns[at]; }

uint8_t k3b_spot_dir(uint8_t at) { return k3b_spot_dirs[at]; }

uint8_t k3b_spot_turn(uint8_t at) { return k3b_spot_turns[at]; }

/* ---- kind $2A ---- */

uint8_t k2a_reach(uint8_t at) { return k2a_reaches[at]; }

uint16_t k2a_speed(uint8_t at) { return k2a_speeds[at]; }

uint8_t k2a_leg(uint8_t variant) { return k2a_legs[variant]; }

/* ---- kinds $54 and $55 ---- */

uint8_t k54_rise(uint8_t way) { return k54_rises[way]; }

uint8_t k55_across(uint8_t way) { return k55_acrosses[way]; }

/* ---- kind $97 ---- */

uint16_t k97_window(uint8_t at) { return k97_windows[at]; }

/* ---- kind $28 ---- */

uint8_t k28_wave(uint8_t at) { return k28_waves[at]; }

/* ---- kind $94's sparks ---- */

uint8_t k94_spark_x(uint8_t at) { return k94_sparks_x[at]; }

uint8_t k94_spark_y(uint8_t at) { return k94_sparks_y[at]; }

/* ---- kinds $A8 and $58 ---- */

uint8_t k_a8_delay(uint8_t at) { return k_a8_delays[at]; }

uint8_t k58_leg(uint8_t at) { return k58_legs[at]; }

uint8_t k58_direction(uint8_t at) { return k58_directions[at]; }

/* ---- kind $73 ---- */

DataRef k73_pictures(void) { return k73_picture_list; }

int16_t k73_touch_dx(uint8_t pose) { return k73_touch_dxs[pose]; }

int16_t k73_touch_dy(uint8_t pose) { return k73_touch_dys[pose]; }

/* ---- a path: its runs of steps, each ending in where the next run is ---- */

uint8_t path_byte(DataRef r, unsigned off) { return r.at + off < path_bytes ? paths[r.at + off] : 0; }

uint16_t path_word(DataRef r, unsigned off) { return (uint16_t)(path_byte(r, off) | path_byte(r, off + 1) << 8); }

DataRef path_skip(DataRef r, unsigned bytes)
{
    DataRef n = { r.at + bytes };

    return n;
}

DataRef path_at(DataRef r, uint16_t next)
{
    DataRef n = { next };

    (void)r;

    return n;
}

/* ---- the chain. A stream word, slide row or step past the decoded ones
   (no caller asks for one) is read as the original read it. ---- */

uint16_t stream_speed(uint8_t i, int word)
{
    return stream_speeds[i][word & (STREAM_WORDS - 1)];
}

DataRef stream_ref(uint8_t x) { return stream_refs[x]; }

uint16_t slide_target(uint8_t row, uint8_t index)
{
    return slide_targets[row % SLIDE_ROWS][index];
}

uint16_t slide_step_word(unsigned at) { return slide_steps[at % SLIDE_STEPS]; }

uint8_t follow_wait(uint8_t index) { return follow_waits[index]; }

uint16_t sweep_step(uint8_t speed) { return sweep_steps[speed]; }

/* this file's section of game.dat (store.h) */
void kinds_e_tables_store(Store *s)
{
    STORE(s, k21_picture_list);
    STORE(s, k98_picture_list);
    STORE(s, k5a_picture_list);
    STORE(s, k8f_picture_list);
    STORE(s, k73_picture_list);
    STORE(s, k31_probe_list);
    STORE(s, k98_probe_list);
    STORE(s, k54_probe_list);
    STORE(s, k55_probe_list);
    STORE(s, k56_probe_list);
    STORE(s, k2e_beside_xs);
    STORE(s, k2e_beside_ys);
    STORE(s, k35_set_bits);
    STORE(s, k3b_ahead_xs);
    STORE(s, k3b_ahead_ys);
    STORE(s, k3b_turns);
    STORE(s, k3b_spot_dirs);
    STORE(s, k3b_spot_turns);
    STORE(s, k2a_reaches);
    STORE(s, k2a_legs);
    STORE(s, k2a_speeds);
    STORE(s, k54_rises);
    STORE(s, k55_acrosses);
    STORE(s, k97_windows);
    STORE(s, k28_waves);
    STORE(s, k94_sparks_x);
    STORE(s, k94_sparks_y);
    STORE(s, k_a8_delays);
    STORE(s, k58_legs);
    STORE(s, k58_directions);
    STORE(s, k73_touch_dxs);
    STORE(s, k73_touch_dys);
    STORE(s, stream_speeds);
    STORE(s, stream_refs);
    store_list(s, &paths, 1, &path_bytes);
    STORE(s, slide_targets);
    STORE(s, slide_steps);
    STORE(s, follow_waits);
    STORE(s, sweep_steps);
}
