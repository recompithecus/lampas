
/*
 * kinds_c_tables.c: the tables the kinds of actor/kinds_c.h read
 * (kinds_c_tables.h), decoded once at load (kinds_c_tables_decode).
 *
 * The kinds' code reads its tables through the data bank the actor loop
 * runs with, $80, whatever the record's comments say: the traces
 * (tools/aladdin/codemap.py over every script's) read $80:D122-$80:D13B
 * (kind $2D), $80:D366-$80:D369 (kind $4F) and $80:D875-$80:D87D (kind
 * $90) as data; $83:D122-$83:D13B and $83:D366 up are code there. So too
 * the words the kinds keep at +$16 and +$29: the picture list at
 * $80:8911 ($81:8911 is code) and the probe lists at $80:D16E ($83:D16E is
 * code) and $80:CF8F.
 *
 * A reader's argument is the original's index (an entry number or a byte
 * offset); every value a byte can hold is decoded, so one past a table
 * gives the bytes after it, as the original's read did.
 */
#include "data/kinds_c_tables.h"
#include "data/pool.h"
#include "data/store.h"

/* its boxes ($D5FF): words by the box's byte offset plus 2 * n; a byte
   offset and n each up to 255 reach word 765 */
#define K68_BOX_WORDS (255 + 2 * 255 + 1)

/* its block steps ($D5A3): by alternation a word, the offset from $D5A3 of
   that alternation's steps, 4 bytes each (x, y words), by pick. The
   alternations its records hold (0 and 1) are decoded; another reads the
   table as the original did */
#define K68_ALTS 4


/* ---- kind $2B: by way its direction ($D0B6), walk ($D0BE), turn ($D0C6)
   and flip ($D0CE); by way the point ahead ($D0D6) and the point on its
   surface ($D0F6), x and y words, [0] ahead and [1] on the surface; its
   probe list ($D116); by n its leg ($D11A) and range ($D11E); its
   partner's half-span ($D2E3) and span ($D2E5) ---- */
static uint8_t k2b_directions[256], k2b_walk_anims[256], k2b_turn_anims[256], k2b_flips[256];

static uint16_t k2b_points_x[2][256], k2b_points_y[2][256];

static DataRef k2b_probe_list;

static uint8_t k2b_legs[256], k2b_ranges[256];

static uint16_t k2b_partner_half_word, k2b_partner_span_word;

/* ---- kind $33: the frames ($D199); the uploads ($D1AA, 6 bytes each, by
   byte offset): tile, source, bytes ---- */
static uint8_t k33_frames[256];

static uint16_t k33_upload_tiles[256], k33_upload_froms[256], k33_upload_byte_counts[256];

/* ---- kind $2D: by facing * 4 where its reach starts ($D122) and how far
   ($D124); by +$07 the throw's frames ($D130) and the frame its copy leaves
   ($D133); by arc the second arc ($D136) and the copy's pose ($D12A); its
   picture list ($8911) ---- */
static uint16_t k2d_reaches_from[256], k2d_reaches[256];

static uint8_t k2d_throws_frames[256], k2d_throws_leave[256], k2d_second_arcs[256], k2d_copy_poses[256];

static DataRef k2d_picture_list;

/* ---- kind $2F: its probe offsets ($D16E) ---- */
static DataRef k2f_probe_list;

/* ---- kind $4F: the four bits ($D366) ---- */
static uint8_t k4f_opened_bits[256];

/* ---- kind $59: the row lamps' places ($D3D0, 4 bytes each): x, y ---- */
static uint16_t k59_lamps_x[256], k59_lamps_y[256];

/* ---- kind $63: its probe list ($D4E5), its picture list ($891D); by
   +$07 * 2 its reach ($D4ED) and its aims ($D4F7, $D4F8) ---- */
static DataRef k63_probe_list, k63_picture_list;

static uint16_t k63_reaches_y[256];

static uint8_t k63_aims_near[256], k63_aims_mid[256];

/* ---- kind $6B: its probe list ($D663) ---- */
static DataRef k6b_probe_list;

/* ---- kind $83: its probe list ($D836); by +$07 its delays ($D83A), top
   speeds ($D83D) and presets ($D840) ---- */
static DataRef k83_probe_list;

static uint8_t k83_delays[256], k83_top_speeds[256], k83_presets[256];

/* ---- kind $3A: by its picture the hold's offsets, x ($D1FE) and y
   ($D210); by its frame his frame, [0] facing right ($D1DE) and [1] left
   ($D1EE) ---- */
static int16_t k3a_holds_x[256], k3a_holds_y[256];

static uint8_t k3a_frames[2][256];

/* ---- kind $23: by part - 1 the children's x ($D06E) and the +$07 they
   give their kind $6D ($D076) ---- */
static uint16_t k23_xs[256];

static uint8_t k23_next_byte07s[256];

/* ---- kind $8D: its picture list ($890B) ---- */
static DataRef k8d_picture_list;

/* ---- kind $41: its probe list ($D29F); by +$07 bits 1-2 the maker's
   pause ($D2A7); by bits 3-4 the timed maker's spawn point ($D2AE) ---- */
static DataRef k41_probe_list;

static uint8_t k41_pauses[256], k41_spawns_at[256];

/* ---- kind $3D: by +$07 the records needed ($D296); the bob's moves
   ($D286, 4 bytes an entry: a word, then its high byte and a pad) ---- */
static uint8_t k3d_records[256];

static int16_t k3d_bob_steps[256];

/* ---- kind $68 (the traces read $D50D-$D65C in bank $80): by +$07 the
   ways ($D50D), the move lists' starts ($D517), the first blocks ($D5C7, 4
   bytes: x, y), the leg blocks ($D5E7) and the waits ($D5EF); the pose by
   shape ($D515); the pauses ($D655); the moves (6 bytes each from $D51F,
   by byte offset: a 24-bit x speed, then y); the directions ($D62F); the
   spots ($D61F, by byte offset: x, y) ---- */
static uint8_t k68_way_counts[256], k68_poses[256], k68_leg_block_counts[256], k68_pauses[256];

static uint8_t k68_move_lists[256], k68_moves_at[256];

static uint16_t k68_start_waits[256], k68_blocks_x[256], k68_blocks_y[256], k68_dir_words[256];

static uint32_t k68_moves_x[256], k68_moves_y[256];

static int16_t k68_spots_x[256], k68_spots_y[256];

static int16_t k68_box_words[K68_BOX_WORDS];

static int16_t k68_block_steps[K68_ALTS][2][256];

/* its tiles ($D633): by shape the first pick's index, then the tile list
   by index (a byte, wrapping), [0] the tile and [1] the one 16 pixels
   below */
static uint8_t k68_tile_firsts[256];

static uint16_t k68_tiles[2][256];

/* ---- kinds $7E, $7F: the circlers' first angles ($D828); kind $7F's
   probe list ($D832) ---- */
static uint16_t k7e_first_angles[256];

static DataRef k7f_probe_list;

/* ---- kind $90: its probe offsets ($CF8F); by +$07 its steps ($D878),
   its preset ($D875), its flights a step ($D87B) ---- */
static DataRef k90_probe_list;

static uint8_t k90_step_counts[256], k90_presets[256], k90_flight_counts[256];

uint8_t k2b_direction(uint8_t way) { return k2b_directions[way]; }

uint8_t k2b_walk_anim(uint8_t way) { return k2b_walk_anims[way]; }

uint8_t k2b_turn_anim(uint8_t way) { return k2b_turn_anims[way]; }

uint8_t k2b_flip(uint8_t way) { return k2b_flips[way]; }

uint16_t k2b_point_x(uint8_t way, int on_surface) { return k2b_points_x[on_surface != 0][way]; }

uint16_t k2b_point_y(uint8_t way, int on_surface) { return k2b_points_y[on_surface != 0][way]; }

DataRef k2b_probes(void) { return k2b_probe_list; }

uint8_t k2b_leg(uint8_t n) { return k2b_legs[n]; }

uint8_t k2b_range(uint8_t n) { return k2b_ranges[n]; }

uint16_t k2b_partner_half(void) { return k2b_partner_half_word; }

uint16_t k2b_partner_span(void) { return k2b_partner_span_word; }

uint8_t k33_frame(uint8_t n) { return k33_frames[n]; }

uint16_t k33_upload_tile(uint8_t at) { return k33_upload_tiles[at]; }

uint16_t k33_upload_from(uint8_t at) { return k33_upload_froms[at]; }

uint16_t k33_upload_bytes(uint8_t at) { return k33_upload_byte_counts[at]; }

uint16_t k2d_reach_from(uint8_t at) { return k2d_reaches_from[at]; }

uint16_t k2d_reach(uint8_t at) { return k2d_reaches[at]; }

uint8_t k2d_throw_frames(uint8_t variant) { return k2d_throws_frames[variant]; }

uint8_t k2d_throw_leaves(uint8_t variant) { return k2d_throws_leave[variant]; }

uint8_t k2d_second_arc(uint8_t arc) { return k2d_second_arcs[arc]; }

uint8_t k2d_copy_pose(uint8_t arc) { return k2d_copy_poses[arc]; }

DataRef k2d_pictures(void) { return k2d_picture_list; }

DataRef k2f_probes(void) { return k2f_probe_list; }

uint8_t k4f_opened_bit(uint8_t n) { return k4f_opened_bits[n]; }

uint16_t k59_lamp_x(uint8_t at) { return k59_lamps_x[at]; }

uint16_t k59_lamp_y(uint8_t at) { return k59_lamps_y[at]; }

DataRef k63_probes(void) { return k63_probe_list; }

DataRef k63_pictures(void) { return k63_picture_list; }

uint16_t k63_reach_y(uint8_t at) { return k63_reaches_y[at]; }

uint8_t k63_aim_near(uint8_t at) { return k63_aims_near[at]; }

uint8_t k63_aim_mid(uint8_t at) { return k63_aims_mid[at]; }

DataRef k6b_probes(void) { return k6b_probe_list; }

DataRef k83_probes(void) { return k83_probe_list; }

uint8_t k83_delay(uint8_t variant) { return k83_delays[variant]; }

uint8_t k83_top_speed(uint8_t variant) { return k83_top_speeds[variant]; }

uint8_t k83_preset(uint8_t variant) { return k83_presets[variant]; }

int16_t k3a_hold_x(uint8_t picture) { return k3a_holds_x[picture]; }

int16_t k3a_hold_y(uint8_t picture) { return k3a_holds_y[picture]; }

uint8_t k3a_frame(uint8_t frame, int facing_left) { return k3a_frames[facing_left != 0][frame]; }

uint16_t k23_x(uint8_t part) { return k23_xs[part]; }

uint8_t k23_next_byte07(uint8_t part) { return k23_next_byte07s[part]; }

DataRef k8d_pictures(void) { return k8d_picture_list; }

DataRef k41_probes(void) { return k41_probe_list; }

uint8_t k41_pause(uint8_t n) { return k41_pauses[n]; }

uint8_t k41_spawn_at(uint8_t n) { return k41_spawns_at[n]; }

uint8_t k3d_records_needed(uint8_t set) { return k3d_records[set]; }

int16_t k3d_bob_step(uint8_t entry) { return k3d_bob_steps[entry]; }

uint8_t k68_ways(uint8_t variant) { return k68_way_counts[variant]; }

uint8_t k68_pose(uint8_t shape) { return k68_poses[shape]; }

uint16_t k68_start_wait(uint8_t variant) { return k68_start_waits[variant]; }

uint16_t k68_block_x(uint8_t variant) { return k68_blocks_x[variant]; }

uint16_t k68_block_y(uint8_t variant) { return k68_blocks_y[variant]; }

uint8_t k68_leg_blocks(uint8_t variant) { return k68_leg_block_counts[variant]; }

uint8_t k68_pause(uint8_t back) { return k68_pauses[back]; }

uint8_t k68_move_list(uint8_t variant) { return k68_move_lists[variant]; }

uint8_t k68_move_at(uint8_t pick) { return k68_moves_at[pick]; }

uint32_t k68_move_x(uint8_t at) { return k68_moves_x[at]; }

uint32_t k68_move_y(uint8_t at) { return k68_moves_y[at]; }

int16_t k68_block_step_x(uint8_t alt, uint8_t pick)
{
    return k68_block_steps[alt % K68_ALTS][0][pick];
}

int16_t k68_block_step_y(uint8_t alt, uint8_t pick)
{
    return k68_block_steps[alt % K68_ALTS][1][pick];
}

uint16_t k68_tile(uint8_t shape, uint8_t pick, int second)
{
    return k68_tiles[second != 0][(uint8_t)(pick + k68_tile_firsts[shape])];
}

int16_t k68_spot_x(uint8_t at) { return k68_spots_x[at]; }

int16_t k68_spot_y(uint8_t at) { return k68_spots_y[at]; }

int16_t k68_box(uint8_t at, uint8_t n) { return k68_box_words[at + 2u * n]; }

uint16_t k68_dirs(uint8_t at) { return k68_dir_words[at]; }

uint16_t k7e_first_angle(uint8_t n) { return k7e_first_angles[n]; }

DataRef k7f_probes(void) { return k7f_probe_list; }

DataRef k90_probes(void) { return k90_probe_list; }

uint8_t k90_steps(uint8_t slot) { return k90_step_counts[slot]; }

uint8_t k90_preset(uint8_t slot) { return k90_presets[slot]; }

uint8_t k90_flights(uint8_t slot) { return k90_flight_counts[slot]; }

/* this file's section of game.dat (store.h) */
void kinds_c_tables_store(Store *s)
{
    STORE(s, k2b_directions);
    STORE(s, k2b_walk_anims);
    STORE(s, k2b_turn_anims);
    STORE(s, k2b_flips);
    STORE(s, k2b_points_x);
    STORE(s, k2b_points_y);
    STORE(s, k2b_probe_list);
    STORE(s, k2b_legs);
    STORE(s, k2b_ranges);
    STORE(s, k2b_partner_half_word);
    STORE(s, k2b_partner_span_word);
    STORE(s, k33_frames);
    STORE(s, k33_upload_tiles);
    STORE(s, k33_upload_froms);
    STORE(s, k33_upload_byte_counts);
    STORE(s, k2d_reaches_from);
    STORE(s, k2d_reaches);
    STORE(s, k2d_throws_frames);
    STORE(s, k2d_throws_leave);
    STORE(s, k2d_second_arcs);
    STORE(s, k2d_copy_poses);
    STORE(s, k2d_picture_list);
    STORE(s, k2f_probe_list);
    STORE(s, k4f_opened_bits);
    STORE(s, k59_lamps_x);
    STORE(s, k59_lamps_y);
    STORE(s, k63_probe_list);
    STORE(s, k63_picture_list);
    STORE(s, k63_reaches_y);
    STORE(s, k63_aims_near);
    STORE(s, k63_aims_mid);
    STORE(s, k6b_probe_list);
    STORE(s, k83_probe_list);
    STORE(s, k83_delays);
    STORE(s, k83_top_speeds);
    STORE(s, k83_presets);
    STORE(s, k3a_holds_x);
    STORE(s, k3a_holds_y);
    STORE(s, k3a_frames);
    STORE(s, k23_xs);
    STORE(s, k23_next_byte07s);
    STORE(s, k8d_picture_list);
    STORE(s, k41_probe_list);
    STORE(s, k41_pauses);
    STORE(s, k41_spawns_at);
    STORE(s, k3d_records);
    STORE(s, k3d_bob_steps);
    STORE(s, k68_way_counts);
    STORE(s, k68_poses);
    STORE(s, k68_leg_block_counts);
    STORE(s, k68_pauses);
    STORE(s, k68_move_lists);
    STORE(s, k68_moves_at);
    STORE(s, k68_start_waits);
    STORE(s, k68_blocks_x);
    STORE(s, k68_blocks_y);
    STORE(s, k68_dir_words);
    STORE(s, k68_moves_x);
    STORE(s, k68_moves_y);
    STORE(s, k68_spots_x);
    STORE(s, k68_spots_y);
    STORE(s, k68_box_words);
    STORE(s, k68_block_steps);
    STORE(s, k68_tile_firsts);
    STORE(s, k68_tiles);
    STORE(s, k7e_first_angles);
    STORE(s, k7f_probe_list);
    STORE(s, k90_probe_list);
    STORE(s, k90_step_counts);
    STORE(s, k90_presets);
    STORE(s, k90_flight_counts);
}
