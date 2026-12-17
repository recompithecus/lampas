
/*
 * kinds_b_tables.c: the tables kinds B's actor kinds read
 * (kinds_b_tables.h), decoded once at load (kinds_b_tables_decode). Every
 * kind runs with the data bank $80, the actor loop's; where a record
 * comment names another bank, the traces (tools/aladdin/codemap.py over
 * build/aladdin/box) settle it, as noted. A reader's argument is the
 * original's index; every value a byte can hold is decoded, so one past a
 * table gives the bytes after it, as the original's read did.
 */
#include "data/kinds_b_tables.h"
#include "data/pool.h"
#include "data/store.h"


/* kind $12's ActorAtPlayer (81:EC02, DB = $80): the motion presets by
   Aladdin's frame at $80:CA03; the traces read $80:CA03 on as data, and
   $81:CA03 and $83:CA03 are code */
static uint8_t at_player_motions[256];

/* kind $3F (83:B19A, DB = $80): its ride test's box by +$07 at $80:D299 */
static uint8_t k3f_test_boxes[256];

/* kind $42 (83:C5DE, 83:C69A): at $80:D2B6 a word by facing, the x offset
   of the block ahead of it. Every trace reads $80:D2B2-$80:D2B9 as data;
   $81:D2B2 on is code */
static uint16_t k42_aheads_x[256];

/* kind $43 (83:B393, DB = $80): by way the carry test's box ($80:D2BE),
   byte pairs of the piece count and the first piece's spawn point
   ($80:D2C1), and its animation ($80:D2C7) */
static uint8_t k43_carry_boxes[256], k43_piece_counts[256], k43_first_spawns[256], k43_anims[256];

/* kind $52's wait (83:D518): pictures at $80:D382 (00 01 02 03 0A), zones
   at $80:D387 (24 24 28 2C 30); the traces read $80:D382-D38B as data;
   $83:D382 is Kind52Start's code */
static uint8_t k52_hurt_pictures[256], k52_hurt_zones[256];

/* kind $5B (83:DF14, its wait 83:DFCD): the delays at $80:D3F8 + its +$07
   (the record's comment says bank $83, but $83:D3F8-D3FC is kind $52's way
   table and $83:D3FD on its code; cov_kind5b_fall's trace read $80:D3FA
   and $80:D404 and none of $83:D3F8 up). The sounds at $80:D3FC + x & $0F;
   the delays' entries 4 up are the same bytes */
static uint8_t k5b_delays[256], k5b_step_sounds[16];

/* kinds $99, $9A (84:A3B7, 84:A446): read $80:D90E-D94D and $80:D96E: 32
   animation bytes at $80:D90E, then 32 words of offsets at $80:D92E */
static uint8_t k99_anims[256];

static uint16_t k99_spreads[32];

/* kind $A2 (84:8249): every trace that ran it read $80:D501 and none
   $84:D501 (its record's DB = $84 is wrong) */
static uint8_t ka2_headings[256];

/* the probe and picture lists, which their kinds parse:
   kind $38's probes at $80:D1D6 (the traces read it there and never $83:D1D6);
   kind $42's probe offsets at $80:D2B2 (4 bytes a probe);
   kind $43's probe list at $80:D2BA (4 bytes);
   kind $57's probes at $80:D3B8 and its picture list at $80:8913, which ActorPictureSend
   reads (the traces read $80:8913-$80:8914 as data and run $81:8913 as code);
   kind $6D's probe list at $80:D667;
   kind $76's picture list (84:8FBA), the word it puts at +$29 ($891B), which ActorPictureSend
   reads in bank $80: the traces read $80:891B-$80:891E as data and run $81:891B as code;
   kind $9A's probes at $80:D96E */
static DataRef k38_probe_list, k42_probe_list, k43_probe_list, k57_probe_list, k57_picture_list,
    k6d_probe_list, k76_picture_list, k9a_probe_list;

uint8_t at_player_motion(uint8_t frame) { return at_player_motions[frame]; }

DataRef k38_probes(void) { return k38_probe_list; }

uint8_t k3f_test_box(uint8_t variant) { return k3f_test_boxes[variant]; }

DataRef k42_probes(void) { return k42_probe_list; }

uint16_t k42_ahead_x(uint8_t facing) { return k42_aheads_x[facing]; }

DataRef k43_probes(void) { return k43_probe_list; }

uint8_t k43_carry_box(uint8_t way) { return k43_carry_boxes[way]; }

uint8_t k43_pieces(uint8_t way) { return k43_piece_counts[way]; }

uint8_t k43_first_spawn_at(uint8_t way) { return k43_first_spawns[way]; }

uint8_t k43_anim(uint8_t way) { return k43_anims[way]; }

DataRef k57_probes(void) { return k57_probe_list; }

DataRef k57_own_pictures(void) { return k57_picture_list; }

uint8_t k52_hurt_picture(uint8_t i) { return k52_hurt_pictures[i]; }

uint8_t k52_hurt_zone(uint8_t i) { return k52_hurt_zones[i]; }

uint8_t k5b_delay(uint8_t variant) { return k5b_delays[variant]; }

uint8_t k5b_step_sound(uint8_t at) { return k5b_step_sounds[at & 0x0F]; }

DataRef k6d_probes(void) { return k6d_probe_list; }

DataRef k76_pictures(void) { return k76_picture_list; }

DataRef k9a_probes(void) { return k9a_probe_list; }

uint8_t k99_anim(uint8_t piece) { return k99_anims[piece]; }

uint16_t k99_spread(uint8_t piece) { return k99_spreads[piece & 0x1F]; }

uint8_t ka2_heading(uint8_t at) { return ka2_headings[at]; }

/* this file's section of game.dat (store.h) */
void kinds_b_tables_store(Store *s)
{
    STORE(s, at_player_motions);
    STORE(s, k3f_test_boxes);
    STORE(s, k42_aheads_x);
    STORE(s, k43_carry_boxes);
    STORE(s, k43_piece_counts);
    STORE(s, k43_first_spawns);
    STORE(s, k43_anims);
    STORE(s, k52_hurt_pictures);
    STORE(s, k52_hurt_zones);
    STORE(s, k5b_delays);
    STORE(s, k5b_step_sounds);
    STORE(s, k99_anims);
    STORE(s, k99_spreads);
    STORE(s, ka2_headings);
    STORE(s, k38_probe_list);
    STORE(s, k42_probe_list);
    STORE(s, k43_probe_list);
    STORE(s, k57_probe_list);
    STORE(s, k57_picture_list);
    STORE(s, k6d_probe_list);
    STORE(s, k76_picture_list);
    STORE(s, k9a_probe_list);
}
