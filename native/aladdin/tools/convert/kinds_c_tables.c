/* kinds_c_tables.c: decodes data/kinds_c_tables.c's tables from the cartridge (convert.h) */
#include "data/kinds_c_tables.c"
#include "convert.h"

#define BANK 0x80

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(BANK, addr)); }

static uint16_t at16(uint16_t addr) { return cart16(cart_offset(BANK, addr)); }

static DataRef ref(uint16_t addr) { return data_ref80(addr); }

static int16_t k68_block_step_read(uint8_t alt, uint8_t pick, unsigned y)
{
    return (int16_t)at16((uint16_t)(0xD5A3 + 2u * y + 4u * pick + at16((uint16_t)(0xD5A3 + 2u * alt))));
}

void kinds_c_tables_decode(void)
{
    for (unsigned i = 0; i < 256; i++) {
        k2b_directions[i] = at8((uint16_t)(0xD0B6 + i));
        k2b_walk_anims[i] = at8((uint16_t)(0xD0BE + i));
        k2b_turn_anims[i] = at8((uint16_t)(0xD0C6 + i));
        k2b_flips[i] = at8((uint16_t)(0xD0CE + i));
        k2b_points_x[0][i] = at16((uint16_t)(0xD0D6 + 4u * i));
        k2b_points_y[0][i] = at16((uint16_t)(0xD0D6 + 4u * i + 2));
        k2b_points_x[1][i] = at16((uint16_t)(0xD0F6 + 4u * i));
        k2b_points_y[1][i] = at16((uint16_t)(0xD0F6 + 4u * i + 2));
        k2b_legs[i] = at8((uint16_t)(0xD11A + i));
        k2b_ranges[i] = at8((uint16_t)(0xD11E + i));

        k33_frames[i] = at8((uint16_t)(0xD199 + i));
        k33_upload_tiles[i] = at16((uint16_t)(0xD1AA + i));
        k33_upload_froms[i] = at16((uint16_t)(0xD1AA + i + 2));
        k33_upload_byte_counts[i] = at16((uint16_t)(0xD1AA + i + 4));

        k2d_reaches_from[i] = at16((uint16_t)(0xD122 + i));
        k2d_reaches[i] = at16((uint16_t)(0xD124 + i));
        k2d_throws_frames[i] = at8((uint16_t)(0xD130 + i));
        k2d_throws_leave[i] = at8((uint16_t)(0xD133 + i));
        k2d_second_arcs[i] = at8((uint16_t)(0xD136 + i));
        k2d_copy_poses[i] = at8((uint16_t)(0xD12A + i));

        k4f_opened_bits[i] = at8((uint16_t)(0xD366 + i));
        k59_lamps_x[i] = at16((uint16_t)(0xD3D0 + i));
        k59_lamps_y[i] = at16((uint16_t)(0xD3D2 + i));
        k63_reaches_y[i] = at16((uint16_t)(0xD4ED + i));
        k63_aims_near[i] = at8((uint16_t)(0xD4F7 + i));
        k63_aims_mid[i] = at8((uint16_t)(0xD4F8 + i));
        k83_delays[i] = at8((uint16_t)(0xD83A + i));
        k83_top_speeds[i] = at8((uint16_t)(0xD83D + i));
        k83_presets[i] = at8((uint16_t)(0xD840 + i));

        k3a_holds_x[i] = (int16_t)at16((uint16_t)(0xD1FE + 2u * i));
        k3a_holds_y[i] = (int16_t)at16((uint16_t)(0xD210 + 2u * i));
        k3a_frames[0][i] = at8((uint16_t)(0xD1DE + i));
        k3a_frames[1][i] = at8((uint16_t)(0xD1EE + i));
        k23_xs[i] = at16((uint16_t)(0xD06E + 2u * i));
        k23_next_byte07s[i] = at8((uint16_t)(0xD076 + i));
        k41_pauses[i] = at8((uint16_t)(0xD2A7 + i));
        k41_spawns_at[i] = at8((uint16_t)(0xD2AE + i));
        k3d_records[i] = at8((uint16_t)(0xD296 + i));
        k3d_bob_steps[i] = (int16_t)at16((uint16_t)(0xD286 + 4u * i));

        k68_way_counts[i] = at8((uint16_t)(0xD50D + i));
        k68_poses[i] = at8((uint16_t)(0xD515 + i));
        k68_start_waits[i] = at16((uint16_t)(0xD5EF + 2u * i));
        k68_blocks_x[i] = at16((uint16_t)(0xD5C7 + 4u * i));
        k68_blocks_y[i] = at16((uint16_t)(0xD5C9 + 4u * i));
        k68_leg_block_counts[i] = at8((uint16_t)(0xD5E7 + i));
        k68_pauses[i] = at8((uint16_t)(0xD655 + i));
        k68_move_lists[i] = at8((uint16_t)(0xD517 + i));
        k68_moves_at[i] = at8((uint16_t)(0xD51F + i));
        k68_moves_x[i] = (uint32_t)at8((uint16_t)(0xD51F + i)) | (uint32_t)at8((uint16_t)(0xD520 + i)) << 8
                       | (uint32_t)at8((uint16_t)(0xD521 + i)) << 16;
        k68_moves_y[i] = (uint32_t)at8((uint16_t)(0xD522 + i)) | (uint32_t)at8((uint16_t)(0xD523 + i)) << 8
                       | (uint32_t)at8((uint16_t)(0xD524 + i)) << 16;
        k68_spots_x[i] = (int16_t)at16((uint16_t)(0xD61F + i));
        k68_spots_y[i] = (int16_t)at16((uint16_t)(0xD621 + i));
        k68_dir_words[i] = at16((uint16_t)(0xD62F + i));
        k68_tile_firsts[i] = at8((uint16_t)(0xD633 + i));
        k68_tiles[0][i] = at16((uint16_t)(0xD633 + i));
        k68_tiles[1][i] = at16((uint16_t)(0xD633 + 2 + i));
        for (unsigned alt = 0; alt < K68_ALTS; alt++) {
            k68_block_steps[alt][0][i] = k68_block_step_read((uint8_t)alt, (uint8_t)i, 0);
            k68_block_steps[alt][1][i] = k68_block_step_read((uint8_t)alt, (uint8_t)i, 1);
        }

        k7e_first_angles[i] = at16((uint16_t)(0xD828 + 2u * i));
        k90_step_counts[i] = at8((uint16_t)(0xD878 + i));
        k90_presets[i] = at8((uint16_t)(0xD875 + i));
        k90_flight_counts[i] = at8((uint16_t)(0xD87B + i));
    }
    for (unsigned w = 0; w < K68_BOX_WORDS; w++)
        k68_box_words[w] = (int16_t)at16((uint16_t)(0xD5FF + w));
    k2b_partner_half_word = at16(0xD2E3);
    k2b_partner_span_word = at16(0xD2E5);
    k2b_probe_list = ref(0xD116);
    k2d_picture_list = ref(0x8911);
    k2f_probe_list = ref(0xD16E);
    k63_probe_list = ref(0xD4E5);
    k63_picture_list = ref(0x891D);
    k6b_probe_list = ref(0xD663);
    k83_probe_list = ref(0xD836);
    k8d_picture_list = ref(0x890B);
    k41_probe_list = ref(0xD29F);
    k7f_probe_list = ref(0xD832);
    k90_probe_list = ref(0xCF8F);
}
