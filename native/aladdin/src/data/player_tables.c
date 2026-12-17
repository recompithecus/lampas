
/*
 * player_tables.c: the tables the player's code reads (player_tables.h),
 * decoded once from the cartridge (player_tables_decode, at data_load). All
 * are in bank $80, where the player's code runs with its data bank.
 *
 * A table the game indexes with a byte is decoded for every value the index
 * can take, so an index past the table's real entries gives the bytes that
 * follow it, as the original read them.
 */
#include "data/player_tables.h"
#include "data/pool.h"
#include "data/store.h"

/* the air steering: the accelerations with the facing (by way * 2 + dash)
   and against it (by way); the top speed with it and the least against it
   (words by way * 4 + dash * 2); the speed it settles to (words by dash) */
#define AIR_TOWARD (2 * 255 + 255 + 1)

#define AIR_SPEEDS (4 * 255 + 2 * 255 + 1)

/* the landing boxes by byte offset (the record's comment says bank $82; the
   routine that reads them runs with DB = $80 and the values only make sense
   there: box 0 is 26, 52, 37, 74, 20, and the original's landing on a
   swinging platform of kind $33 puts his y 37 above its y). The offsets a
   caller gives are small; one past the decoded ones is read as the original
   read it. */
#define LAND_BOXES 256


/* the facing by pad 1's Right and Left bits */
static uint8_t pad_facings[4];

/* the moves' animations: by kind its row's offset in this same table, then
   by the row's offset plus the move (8-bit, as the original's X) the
   animation */
static uint8_t move_anims[256];

static uint8_t air_accels_toward[AIR_TOWARD], air_accels_against[256];

static uint16_t air_tops_toward[AIR_SPEEDS], air_leasts_against[AIR_SPEEDS], air_settles[256];

/* the jump's motion presets by the speed's low two bits */
static uint8_t jump_presets[4];

/* the apple throw by pose: the hand's x and y (words), the apple's course
   (bytes, one a pose: $22 $43 $22 $22; the original's PlayerAppleThrow has
   pulled the pose back into Y by the time it reads the course) */
static uint16_t throws_x[4], throws_y[4];

static uint8_t throw_courses[4];

/* his boxes, 10 bytes each in the cartridge, by box (the box times 10 is
   8-bit as the original's X, so box 26 on reads the earlier bytes again) */
static PlayerBoxEntry player_boxes[256];

/* the camera's aim by its push */
static uint8_t camera_aims[256];

/* the screen's limits across (0) and down (1): the least and the most */
static uint16_t screen_lows[2], screen_highs[2];

static LandBox land_boxes[LAND_BOXES];

/* the offsets he is attached at, an x and a y byte by number (the number
   times 2 is 8-bit as the original's X) */
static uint8_t attach_xs[256], attach_ys[256];

/* the held states by frame, and the bounce's rows */
static uint8_t held_presets[256], held_spawns[256], held_boxes[256], bounce_rows[256];

/* the carpet: the direction by pad 1's low four bits; per direction its
   rates for the ride with kind 1 (0) or the other (1), across and down; its
   tilt by direction */
static uint8_t carpet_directions[16];

static uint8_t carpet_rates_x[2][256], carpet_rates_y[2][256];

static uint8_t carpet_tilts[256];

/* his picture lists, as his record's +$29 gets them: his own and the carpet
   ride's */
static DataRef player_picture_list, player_carpet_picture_list;

/* by level (8-bit, as the original's X), what follows its end */
static uint8_t stage_ends[256];

uint8_t pad_facing(uint8_t right_left) { return pad_facings[right_left & 0x03]; }

uint8_t anim_of_move(uint8_t kind, uint8_t move) { return move_anims[(uint8_t)(move_anims[kind] + move)]; }

uint8_t air_accel_toward(uint8_t way, uint8_t dash) { return air_accels_toward[2u * way + dash]; }

uint8_t air_accel_against(uint8_t way) { return air_accels_against[way]; }

uint16_t air_top_toward(uint8_t way, uint8_t dash) { return air_tops_toward[4u * way + 2u * dash]; }

uint16_t air_least_against(uint8_t way, uint8_t dash) { return air_leasts_against[4u * way + 2u * dash]; }

uint16_t air_settle(uint8_t dash) { return air_settles[dash]; }

uint8_t jump_preset(uint8_t speed_low_bits) { return jump_presets[speed_low_bits & 0x03]; }

uint16_t throw_x(uint8_t pose) { return throws_x[pose & 0x03]; }

uint16_t throw_y(uint8_t pose) { return throws_y[pose & 0x03]; }

uint8_t throw_course(uint8_t pose) { return throw_courses[pose & 0x03]; }

PlayerBoxEntry player_box_entry(uint8_t box) { return player_boxes[box]; }

uint8_t camera_aim_of_push(uint8_t push) { return camera_aims[push]; }

uint16_t screen_limit_low(uint8_t side) { return screen_lows[side ? 1 : 0]; }

uint16_t screen_limit_high(uint8_t side) { return screen_highs[side ? 1 : 0]; }

LandBox land_box(uint16_t box) { return land_boxes[box % LAND_BOXES]; }

uint8_t attach_offset_x(uint8_t n) { return attach_xs[n]; }

uint8_t attach_offset_y(uint8_t n) { return attach_ys[n]; }

uint8_t held_preset(uint8_t frame) { return held_presets[frame]; }

uint8_t held_spawn_at(uint8_t frame) { return held_spawns[frame]; }

uint8_t held_box(uint8_t frame) { return held_boxes[frame]; }

uint8_t bounce_row(uint8_t at) { return bounce_rows[at]; }

uint8_t carpet_direction(uint8_t pad_low4) { return carpet_directions[pad_low4 & 0x0F]; }

uint8_t carpet_rate_x(int alt, uint8_t direction) { return carpet_rates_x[alt ? 1 : 0][direction]; }

uint8_t carpet_rate_y(int alt, uint8_t direction) { return carpet_rates_y[alt ? 1 : 0][direction]; }

uint8_t carpet_tilt(uint8_t direction) { return carpet_tilts[direction]; }

DataRef player_pictures(void) { return player_picture_list; }

DataRef player_carpet_pictures(void) { return player_carpet_picture_list; }

uint8_t stage_goes_on(uint16_t level) { return stage_ends[(uint8_t)level]; }

/* this file's section of game.dat (store.h) */
void player_tables_store(Store *s)
{
    STORE(s, pad_facings);
    STORE(s, move_anims);
    STORE(s, air_accels_toward);
    STORE(s, air_accels_against);
    STORE(s, air_tops_toward);
    STORE(s, air_leasts_against);
    STORE(s, air_settles);
    STORE(s, jump_presets);
    STORE(s, throws_x);
    STORE(s, throws_y);
    STORE(s, throw_courses);
    STORE(s, player_boxes);
    STORE(s, camera_aims);
    STORE(s, screen_lows);
    STORE(s, screen_highs);
    STORE(s, land_boxes);
    STORE(s, attach_xs);
    STORE(s, attach_ys);
    STORE(s, held_presets);
    STORE(s, held_spawns);
    STORE(s, held_boxes);
    STORE(s, bounce_rows);
    STORE(s, carpet_directions);
    STORE(s, carpet_rates_x);
    STORE(s, carpet_rates_y);
    STORE(s, carpet_tilts);
    STORE(s, player_picture_list);
    STORE(s, player_carpet_picture_list);
    STORE(s, stage_ends);
}
