/* player_tables.c: decodes data/player_tables.c's tables from the cartridge (convert.h) */
#include "data/player_tables.c"
#include "convert.h"

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(0x80, addr)); }

static uint16_t at16(uint16_t addr) { return cart16(cart_offset(0x80, addr)); }

static LandBox land_box_at(uint16_t box)
{
    uint32_t o = cart_offset(0x80, (uint16_t)(0xBE92 + box));
    LandBox b;

    b.x_offset = cart16(o);
    b.width = cart16(o + 2);
    b.y_offset = cart16(o + 4);
    b.height = cart16(o + 6);
    b.below = cart16(o + 8);
    return b;
}

void player_tables_decode(void)
{
    for (unsigned i = 0; i < 4; i++) {
        pad_facings[i] = at8((uint16_t)(0xC72C + i));
        jump_presets[i] = at8((uint16_t)(0xC730 + i));
        throws_x[i] = at16((uint16_t)(0xC718 + 2u * i));
        throws_y[i] = at16((uint16_t)(0xC720 + 2u * i));
        throw_courses[i] = at8((uint16_t)(0xC728 + i));
    }
    for (unsigned i = 0; i < AIR_TOWARD; i++)
        air_accels_toward[i] = at8((uint16_t)(0xC781 + i));
    for (unsigned i = 0; i < AIR_SPEEDS; i++) {
        air_tops_toward[i] = at16((uint16_t)(0xC78A + i));
        air_leasts_against[i] = at16((uint16_t)(0xC796 + i));
    }
    for (unsigned i = 0; i < 2; i++) {
        screen_lows[i] = at16(i ? 0xC9C9 : 0xC9B9);
        screen_highs[i] = at16(i ? 0xC9CB : 0xC9BB);
    }
    for (unsigned i = 0; i < 16; i++)
        carpet_directions[i] = at8((uint16_t)(0xC7AA + i));
    for (unsigned i = 0; i < LAND_BOXES; i++)
        land_boxes[i] = land_box_at((uint16_t)i);
    for (unsigned i = 0; i < 256; i++) {
        uint16_t e = (uint16_t)(0xC7EB + (uint8_t)(i * 10u));
        PlayerBoxEntry b;

        move_anims[i] = at8((uint16_t)(0xC9D3 + i));
        air_accels_against[i] = at8((uint16_t)(0xC787 + i));
        air_settles[i] = at16((uint16_t)(0xC7A2 + 2u * i));
        b.offset_x = at16(e);
        b.offset_y = at16((uint16_t)(e + 2));
        b.half_w = at16((uint16_t)(e + 4));
        b.half_h = at16((uint16_t)(e + 6));
        b.probes = data_ref80(at16((uint16_t)(e + 8)));
        player_boxes[i] = b;
        camera_aims[i] = at8((uint16_t)(0xC7E8 + i));
        attach_xs[i] = at8((uint16_t)(0xFE44 + (uint8_t)(i << 1)));
        attach_ys[i] = at8((uint16_t)(0xFE45 + (uint8_t)(i << 1)));
        held_presets[i] = at8((uint16_t)(0xC734 + i));
        held_spawns[i] = at8((uint16_t)(0xC748 + i));
        held_boxes[i] = at8((uint16_t)(0xC75C + i));
        bounce_rows[i] = at8((uint16_t)(0xC770 + i));
        carpet_rates_x[0][i] = at8((uint16_t)(0xC7B5 + (uint8_t)(i << 1)));
        carpet_rates_y[0][i] = at8((uint16_t)(0xC7B6 + (uint8_t)(i << 1)));
        carpet_rates_x[1][i] = at8((uint16_t)(0xC7CB + (uint8_t)(i << 1)));
        carpet_rates_y[1][i] = at8((uint16_t)(0xC7CC + (uint8_t)(i << 1)));
        carpet_tilts[i] = at8((uint16_t)(0xC7E1 + i));
        stage_ends[i] = at8((uint16_t)(0xC6F2 + i));
    }
    player_picture_list = data_ref80(0x8907);
    player_carpet_picture_list = data_ref80(0x8917);
}
