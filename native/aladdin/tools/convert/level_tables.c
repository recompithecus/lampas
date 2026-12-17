/* level_tables.c: decodes data/level_tables.c's tables from the cartridge (convert.h) */
#include "data/level_tables.c"
#include "convert.h"

#define BANK 0x80

#define DEMO_INPUTS 0xB724

#define DEMO_SEQUENCES 0xB6FD

#define DEMO_STAGES 0xB70A

#define DEMO_RESTARTS 0xB717

#define PROGRESS 0xB73E

#define PLAYER_KINDS 0xB764

#define PLAYER_BYTES 0xB781

#define COMPANIONS 0xB7BB

#define SONGS 0xB8EF

#define EXIT_BY_VIEW 0xB96B

#define NEXT_SEQUENCE 0xB988

#define CONTROL_MASKS 0xB9E2

#define CONTROL_TABLE_BYTES 8

#define VIEW_EDGE_LIMITS 0xC9B9

#define SPOT_TABLE 0xEC1E

#define RESTART_X 0xF015

#define FLAG_MASKS 0xD27E

#define FLAG_BITS 0xBCA1

#define FLAG_SPOTS 0xD24A

#define LEVEL_PROGRESS 0xB933

#define BAND_STARTS 0xC5D6

#define BAND_STEPS 0xC5C0

#define BAND_MOST 0xC5EC

#define PASSWORD_START 0xFDD1

#define PASSWORD_LIST 0xFDD5

#define PASSWORD_PARTS 0xFE36

#define PASSWORD_HEALTH 0xFE3C

#define PASSWORD_ROW_BITS 0xFE22

#define PASSWORD_SLOT_VRAM 0xFE2E     /* the slots' video addresses */

#define LEVEL6_BANDS 0xB991

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(BANK, addr)); }

static uint16_t at16(uint16_t addr) { return cart16(cart_offset(BANK, addr)); }

/* the record's order: action 1's table first ($B9E2), then 0's, 2's, 3's */
static const uint8_t table_of_action[4] = { 1, 0, 2, 3 };

static uint16_t control_mask_read(uint8_t option, unsigned action)
{
    return at16((uint16_t)(CONTROL_MASKS + CONTROL_TABLE_BYTES * table_of_action[action & 3] + 2 * option));
}

static uint16_t spot_offset(uint16_t level) { return at16((uint16_t)(SPOT_TABLE + 2 * level)); }

static uint8_t spot_count_read(uint16_t level) { return at8((uint16_t)(SPOT_TABLE + spot_offset(level))); }

static DataRef spot_list_read(uint16_t level)
{
    DataRef r;

    r.at = pool_ref(cart_offset(BANK, (uint16_t)(SPOT_TABLE + 1 + spot_offset(level))), SPOT_BYTES * (spot_count_read(level) + 1u));
    return r;
}

static SlotCell slot_cell_read(unsigned slot)
{
    VideoPlaces p;
    SlotCell c = { 0, (VideoMap)0, 0, 0 };

    video_places_into(&p, at16((uint16_t)(PASSWORD_SLOT_VRAM + 2 * slot)), 1, 0);
    if (!p.count || p.at[0].kind != PLACE_MAP)
        return c;
    c.shown = 1;
    c.map = (VideoMap)p.at[0].object;
    c.x = p.at[0].x;
    c.y = p.at[0].y;
    return c;
}

void level_tables_decode(void)
{
    for (unsigned i = 0; i < N; i++) {
        uint8_t b = (uint8_t)i;

        demo_inputs[i] = at16((uint16_t)(DEMO_INPUTS + 2 * b));
        demo_sequences[i] = at8((uint16_t)(DEMO_SEQUENCES + b));
        demo_stages[i] = at8((uint16_t)(DEMO_STAGES + b));
        demo_restarts[i] = at8((uint16_t)(DEMO_RESTARTS + b));
        progress[i] = at8((uint16_t)(PROGRESS + b));
        next_sequences[i] = at8((uint16_t)(NEXT_SEQUENCE + b));
        player_kinds[i] = at8((uint16_t)(PLAYER_KINDS + b));
        player_bytes[i] = at8((uint16_t)(PLAYER_BYTES + b));
        companions[i] = at8((uint16_t)(COMPANIONS + b));
        songs[i] = at8((uint16_t)(SONGS + b));
        restart_xs[i] = at16((uint16_t)(RESTART_X + 2 * b));
        exits_by_view[i] = at8((uint16_t)(EXIT_BY_VIEW + b)) != 0;
        progress_sequences[i] = at8((uint16_t)(LEVEL_PROGRESS + (uint8_t)(b << 1)));
        progress_stages[i] = at8((uint16_t)(LEVEL_PROGRESS + 1 + (uint8_t)(b << 1)));
        for (unsigned action = 0; action < 4; action++)
            control_masks[i][action] = control_mask_read(b, action);
        spot_counts[i] = spot_count_read((uint16_t)i);
        spot_lists[i] = spot_list_read((uint16_t)i);
        view_edge_limits[i] = at16((uint16_t)(VIEW_EDGE_LIMITS + 2 * i));
        flag_masks[i] = at8((uint16_t)(FLAG_MASKS + b));
        flag_spot_lists[i] = at8((uint16_t)(FLAG_SPOTS + (uint8_t)((uint8_t)(b - 0x0E) << 1)));
        flag_spot_counts[i] = at8((uint16_t)(FLAG_SPOTS + b));
        flag_spot_xs[i] = at16((uint16_t)(FLAG_SPOTS + 1 + b));
        flag_spot_ys[i] = at16((uint16_t)(FLAG_SPOTS + 3 + b));
        band_starts[i] = at16((uint16_t)(BAND_STARTS + 2 * i));
        band_steps[i] = at16((uint16_t)(BAND_STEPS + 2 * i));
        band_most[i] = at16((uint16_t)(BAND_MOST + 2 * i));
        level6_lines[i] = at8((uint16_t)(LEVEL6_BANDS + 1 + i));
        password_starts[i] = at8((uint16_t)(PASSWORD_START + i));
        password_parts[i] = at8((uint16_t)(PASSWORD_PARTS + i));
        password_healths[i] = at8((uint16_t)(PASSWORD_HEALTH + b));
        password_rows[i] = at16((uint16_t)(PASSWORD_ROW_BITS + 2 * i));
    }
    for (unsigned f = 0; f < 8; f++)
        flag_bits[f] = at8((uint16_t)(FLAG_BITS + f));
    level6_bands = at8(LEVEL6_BANDS);
    for (unsigned i = 0; i < 4 * N; i++)
        passwords[i] = at8((uint16_t)(PASSWORD_LIST + i));
    for (unsigned slot = 0; slot < PASSWORD_SLOTS; slot++)
        slot_cells[slot] = slot_cell_read(slot);
}
