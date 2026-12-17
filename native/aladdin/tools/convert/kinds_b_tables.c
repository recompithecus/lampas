/* kinds_b_tables.c: decodes data/kinds_b_tables.c's tables from the cartridge (convert.h) */
#include "data/kinds_b_tables.c"
#include "convert.h"

static uint8_t at8(uint8_t bank, uint16_t addr) { return cart8(cart_offset(bank, addr)); }

static uint16_t at16(uint8_t bank, uint16_t addr) { return cart16(cart_offset(bank, addr)); }

static DataRef ref(uint8_t bank, uint16_t addr) { (void)bank; return data_ref80(addr); }

void kinds_b_tables_decode(void)
{
    for (unsigned i = 0; i < 256; i++) {
        at_player_motions[i] = at8(0x80, (uint16_t)(0xCA03 + i));
        k3f_test_boxes[i] = at8(0x80, (uint16_t)(0xD299 + i));
        k42_aheads_x[i] = at16(0x80, (uint16_t)(0xD2B6 + 2u * i));
        k43_carry_boxes[i] = at8(0x80, (uint16_t)(0xD2BE + i));
        k43_piece_counts[i] = at8(0x80, (uint16_t)(0xD2C1 + 2u * i));
        k43_first_spawns[i] = at8(0x80, (uint16_t)(0xD2C2 + 2u * i));
        k43_anims[i] = at8(0x80, (uint16_t)(0xD2C7 + i));
        k52_hurt_pictures[i] = at8(0x80, (uint16_t)(0xD382 + i));
        k52_hurt_zones[i] = at8(0x80, (uint16_t)(0xD387 + i));
        k5b_delays[i] = at8(0x80, (uint16_t)(0xD3F8 + i));
        k99_anims[i] = at8(0x80, (uint16_t)(0xD90E + i));
        ka2_headings[i] = at8(0x80, (uint16_t)(0xD501 + i));
    }
    for (unsigned i = 0; i < 16; i++)
        k5b_step_sounds[i] = at8(0x80, (uint16_t)(0xD3FC + i));
    for (unsigned i = 0; i < 32; i++)
        k99_spreads[i] = at16(0x80, (uint16_t)(0xD92E + 2u * i));
    k38_probe_list = ref(0x80, 0xD1D6);
    k42_probe_list = ref(0x80, 0xD2B2);
    k43_probe_list = ref(0x80, 0xD2BA);
    k57_probe_list = ref(0x80, 0xD3B8);
    k57_picture_list = ref(0x80, 0x8913);
    k6d_probe_list = ref(0x80, 0xD667);
    k76_picture_list = ref(0x80, 0x891B);
    k9a_probe_list = ref(0x80, 0xD96E);
}
