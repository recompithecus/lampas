#include "data/pool.h"
#include "data/store.h"

#include "data/level_tables.h"

#define N 256                   /* the values of a byte; the decoded part of a wider index */

#define SPOT_BYTES 6

static uint8_t level6_bands;

static uint8_t level6_lines[N];

typedef struct SlotCell {
    int shown;                  /* the slot's picture is in a map */
    VideoMap map;
    unsigned x, y;
} SlotCell;

static SlotCell slot_cells[PASSWORD_SLOTS];

/* the map and top left cell of the slot's picture: the table's word is its video address; 0 if it is not in a map */
int password_slot_cell(unsigned slot, VideoMap *map, unsigned *x, unsigned *y)
{
    SlotCell c = slot_cells[slot % PASSWORD_SLOTS];

    if (slot >= PASSWORD_SLOTS || !c.shown)
        return 0;
    *map = c.map;
    *x = c.x;
    *y = c.y;
    return 1;
}

uint8_t level6_band_count(void) { return level6_bands; }

uint8_t level6_band_lines(unsigned band) { return level6_lines[band % N]; }


/* the demos */
static uint16_t demo_inputs[N];

static uint8_t demo_sequences[N], demo_stages[N], demo_restarts[N];

/* the progress table, by entry (a sequence's first entry is the entry at the sequence) */
static uint8_t progress[N];

static uint8_t next_sequences[N];

/* by level */
static uint8_t player_kinds[N], player_bytes[N], companions[N], songs[N];

static uint16_t restart_xs[N];

static uint8_t exits_by_view[N];

static uint8_t progress_sequences[N], progress_stages[N];

/* the control options' masks: by option, action 0-3 */
static uint16_t control_masks[N][4];

/* the exit spots, by level: how many, and where the list is */
static uint8_t spot_counts[N];

static DataRef spot_lists[N];

static uint16_t view_edge_limits[N];

/* the switch flags: the mask by stage, each flag's bit */
static uint8_t flag_masks[N];

static uint8_t flag_bits[8];

/* the flagged spots: by level, its list's place in the table (a byte, so
   a list's spots wrap within it); by that place, its count and the x and y
   of a spot there */
static uint8_t flag_spot_lists[N];

static uint8_t flag_spot_counts[N];

static uint16_t flag_spot_xs[N], flag_spot_ys[N];

/* level 6's bands */
static uint16_t band_starts[N], band_steps[N], band_most[N];

/* the password screen */
static uint8_t password_starts[N];

static uint8_t passwords[4 * N];             /* 4 pictures a password */

static uint8_t password_parts[N];

static uint8_t password_healths[N];

static uint16_t password_rows[N];

uint16_t demo_input_start(uint8_t demo) { return demo_inputs[demo]; }

uint8_t demo_sequence(uint8_t demo) { return demo_sequences[demo]; }

uint8_t demo_stage(uint8_t demo) { return demo_stages[demo]; }

uint8_t demo_restart(uint8_t demo) { return demo_restarts[demo]; }

uint8_t progress_first(uint8_t sequence) { return progress[sequence]; }

uint8_t progress_level(uint8_t entry) { return progress[entry]; }

uint8_t level_player_kind(uint8_t level) { return player_kinds[level]; }

uint8_t level_player_byte(uint8_t level) { return player_bytes[level]; }

uint8_t level_companion(uint8_t level) { return companions[level]; }

uint8_t level_song(uint8_t level) { return songs[level]; }

uint16_t control_option_mask(uint8_t option, unsigned action) { return control_masks[option][action & 3]; }

uint16_t level_restart_x(uint8_t level) { return restart_xs[level]; }

bool level_exit_by_view(uint8_t level) { return exits_by_view[level] != 0; }

uint8_t progress_next_sequence(uint8_t sequence) { return next_sequences[sequence]; }

uint8_t level_spot_count(uint16_t level) { return level < N ? spot_counts[level] : 0; }

DataRef level_spot_list(uint16_t level) { return spot_lists[level % N]; }

uint16_t spot_x(DataRef list, unsigned spot) { return pool16(list.at + SPOT_BYTES * spot); }

uint16_t spot_y(DataRef list, unsigned spot) { return pool16(list.at + SPOT_BYTES * spot + 2); }

uint8_t spot_leads_to(DataRef list, unsigned spot) { return pool8(list.at + SPOT_BYTES * spot + 5); }

uint16_t view_edge_limit(unsigned which)
{
    return view_edge_limits[which % N];
}

uint8_t level_flag_mask(uint8_t stage) { return flag_masks[stage]; }

uint8_t flag_bit(unsigned flag) { return flag_bits[flag & 7]; }

uint8_t flag_spot_count(uint8_t level) { return flag_spot_counts[flag_spot_lists[level]]; }

uint16_t flag_spot_x(uint8_t level, unsigned i) { return flag_spot_xs[(uint8_t)(flag_spot_lists[level] + 4 * i)]; }

uint16_t flag_spot_y(uint8_t level, unsigned i) { return flag_spot_ys[(uint8_t)(flag_spot_lists[level] + 4 * i)]; }

uint8_t level_progress_sequence(uint8_t level) { return progress_sequences[level]; }

uint8_t level_progress_stage(uint8_t level) { return progress_stages[level]; }

uint16_t band_start_speed(unsigned band) { return band_starts[band % N]; }

uint16_t band_speed_step(unsigned band) { return band_steps[band % N]; }

uint16_t band_most_speed(unsigned band) { return band_most[band % N]; }

uint8_t password_start_picture(unsigned slot) { return password_starts[slot % N]; }

uint8_t password_entry(unsigned password, unsigned slot)
{
    return passwords[(4 * password + slot) % (4 * N)];
}

uint8_t password_part(unsigned password) { return password_parts[password % N]; }

uint8_t password_health(uint8_t part) { return password_healths[part]; }

uint16_t password_row_bits(unsigned picture) { return password_rows[picture % N]; }

/* this file's section of game.dat (store.h) */
void level_tables_store(Store *s)
{
    STORE(s, level6_bands);
    STORE(s, level6_lines);
    STORE(s, slot_cells);
    STORE(s, demo_inputs);
    STORE(s, demo_sequences);
    STORE(s, demo_stages);
    STORE(s, demo_restarts);
    STORE(s, progress);
    STORE(s, next_sequences);
    STORE(s, player_kinds);
    STORE(s, player_bytes);
    STORE(s, companions);
    STORE(s, songs);
    STORE(s, restart_xs);
    STORE(s, exits_by_view);
    STORE(s, progress_sequences);
    STORE(s, progress_stages);
    STORE(s, control_masks);
    STORE(s, spot_counts);
    STORE(s, spot_lists);
    STORE(s, view_edge_limits);
    STORE(s, flag_masks);
    STORE(s, flag_bits);
    STORE(s, flag_spot_lists);
    STORE(s, flag_spot_counts);
    STORE(s, flag_spot_xs);
    STORE(s, flag_spot_ys);
    STORE(s, band_starts);
    STORE(s, band_steps);
    STORE(s, band_most);
    STORE(s, password_starts);
    STORE(s, passwords);
    STORE(s, password_parts);
    STORE(s, password_healths);
    STORE(s, password_rows);
}
