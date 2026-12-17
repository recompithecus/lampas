/* actor_a_tables.c: decodes data/actor_a_tables.c's tables from the cartridge (convert.h) */
#include "data/actor_a_tables.c"
#include "convert.h"

static uint8_t at8(uint8_t bank, uint16_t addr) { return cart8(cart_offset(bank, addr)); }

static uint16_t at16(uint8_t bank, uint16_t addr) { return cart16(cart_offset(bank, addr)); }

/* three bytes as the original read them, each address wrapping in its bank */
static uint32_t at24(uint8_t bank, uint16_t addr)
{
    return (uint32_t)at8(bank, addr) | (uint32_t)at8(bank, (uint16_t)(addr + 1)) << 8
           | (uint32_t)at8(bank, (uint16_t)(addr + 2)) << 16;
}

static DirectionStep direction_step_read(uint16_t direction)
{
    DirectionStep s;
    uint16_t at = (uint16_t)(direction + DIRECTION_FIRST);

    s.x[0] = at8(0x82, (uint16_t)(0xC000 + at));
    s.x[1] = at8(0x82, (uint16_t)(0xC409 + at));
    s.x[2] = at8(0x82, (uint16_t)(0xC812 + at));
    s.y[0] = at8(0x82, (uint16_t)(0xCC1B + at));
    s.y[1] = at8(0x82, (uint16_t)(0xD024 + at));
    s.y[2] = at8(0x82, (uint16_t)(0xD42D + at));
    return s;
}

void actor_a_tables_decode(void)
{
    for (unsigned at = 0; at < 256; at++) {
        ViewBox v;
        HitBox h;
        FrontBox f;
        Zone z;
        RingStep r;
        ReachEntry e;
        HopEntry p = { 0 };
        K6ESpawn k;

        v.x_off = at16(0x80, (uint16_t)(0xCE73 + at));
        v.x_span = at16(0x80, (uint16_t)(0xCE75 + at));
        v.y_off = at16(0x80, (uint16_t)(0xCE77 + at));
        v.y_span = at16(0x80, (uint16_t)(0xCE79 + at));
        range_boxes[at] = v;
        h.half_w = at16(0x80, (uint16_t)(0xC29A + 4u * at));
        h.half_h = at16(0x80, (uint16_t)(0xC29C + 4u * at));
        hit_boxes[at] = h;
        h.half_w = at16(0x80, (uint16_t)(0xBC43 + at));
        h.half_h = at16(0x80, (uint16_t)(0xBC45 + at));
        near_boxes[at] = h;
        near_spans_x[at] = at16(0x80, (uint16_t)(0xBC7B + at));
        near_spans_y[at] = at16(0x80, (uint16_t)(0xBC85 + at));
        f.half_h = at16(0x80, (uint16_t)(0xBC8F + at));
        f.off_right = at16(0x80, (uint16_t)(0xBC91 + at));
        f.off_left = at16(0x80, (uint16_t)(0xBC93 + at));
        front_boxes[at] = f;
        directions_by_band[at] = at8(0x80, (uint16_t)(0xBBE3 + at));
        directions_by_step[at] = at8(0x80, (uint16_t)(0xBC03 + at));
        h.half_w = at16(0x80, (uint16_t)(0xC580 + 4u * at));
        h.half_h = at16(0x80, (uint16_t)(0xC582 + 4u * at));
        second_pool_boxes[at] = h;
        z.half_w = at8(0x80, (uint16_t)(0xBDA6 + at));
        z.half_h = at8(0x80, (uint16_t)(0xBDA7 + at));
        z.ahead = (int8_t)at8(0x80, (uint16_t)(0xBDA8 + at));
        z.down = (int8_t)at8(0x80, (uint16_t)(0xBDA9 + at));
        zones[at] = z;
        r.dx = at16(0x80, (uint16_t)(0xD36E + at));
        r.dy = at16(0x80, (uint16_t)(0xD370 + at));
        ring_steps[at] = r;
        h.half_w = at16(0x80, (uint16_t)(0xBD66 + at));
        h.half_h = at16(0x80, (uint16_t)(0xBD68 + at));
        solid_boxes[at] = h;

        frame_y_steps[at] = at16(0x80, (uint16_t)(0xD1CE + 2u * at));
        aheads_5[at] = at16(0x80, (uint16_t)(0xD176 + 2u * at));
        frame_y_steps_83[at] = at16(0x80, (uint16_t)(0xD673 + 2u * at));
        a5_speeds_x[at] = at24(0x80, (uint16_t)(0xCFB7 + at));
        a5_speeds_y[at] = at24(0x80, (uint16_t)(0xCFCF + at));
        a5_spots_x[at] = at16(0x80, (uint16_t)(0xD02C + at));
        a5_spots_y[at] = at16(0x80, (uint16_t)(0xD02E + at));

        e.across = at8(0x80, (uint16_t)(0xD9B0 + at));
        e.down = at8(0x80, (uint16_t)(0xD9B1 + at));
        e.speed = at8(0x80, (uint16_t)(0xD9B2 + at));
        e.step = at8(0x80, (uint16_t)(0xD9B3 + at));
        e.limit = at8(0x80, (uint16_t)(0xD9B4 + at));
        reach_entries[at] = e;
        p.gravity = at8(0x80, (uint16_t)(0xD9BF + at));
        p.up = at16(0x80, (uint16_t)(0xD9C0 + at));
        p.across = at16(0x80, (uint16_t)(0xD9C2 + at));
        hop_entries[at] = p;

        anims_by_40[at] = at8(0x80, (uint16_t)(0xD714 + at));
        start_by_40_words[at] = at16(0x80, (uint16_t)(0xD6EB + 2u * at));
        start_by_40_bytes[at] = at8(0x80, (uint16_t)(0xD70B + at));
        parities[at] = at8(0x80, (uint16_t)(0xD6B9 + at));

        k7d_heights[at] = at16(0x80, (uint16_t)(0xD7D2 + 2u * at));
        risers_up[at] = at8(0x80, (uint16_t)(0xD7BE + at));
        risers_down[at] = at8(0x80, (uint16_t)(0xD7C1 + at));
        k89_priorities[at] = at8(0x80, (uint16_t)(0xD7C8 + at));
        grabber_shakes[at] = (int16_t)at16(0x80, (uint16_t)(0xD2D3 + at8(0x80, (uint16_t)(0xD2CA + at))));

        k.scroll_x = at16(0x80, (uint16_t)(0xD687 + at));
        k.byte07 = at8(0x80, (uint16_t)(0xD689 + at));
        k.slot = at8(0x80, (uint16_t)(0xD68A + at));
        k6e_spawns[at] = k;
        k6e_motions[at] = at8(0x80, (uint16_t)(0xD69C + at));
        k6e_pairs[at] = at8(0x80, (uint16_t)(0xD69F + at));
        k6e_frames[at] = at8(0x80, (uint16_t)(0xD67B + at));
        k6e_touch_dxs[at] = at16(0x80, (uint16_t)(0xD6AB + 2u * at));

        ka3_anims[at] = at8(0x80, (uint16_t)(0xD507 + at));
        ka3_steps[at] = (int16_t)at16(0x80, (uint16_t)(0xD509 + 2u * at));
    }
    for (unsigned chance = 0; chance < 32; chance++) {
        drop_sorts_maybe[chance] = at8(0x80, (uint16_t)(0xD31E + chance));
        drop_sorts_always[chance] = at8(0x80, (uint16_t)(0xD33E + chance));
    }
    for (unsigned facing = 0; facing < 2; facing++) {
        uint16_t at = (uint16_t)(0xD7CA + 4u * facing);

        backdrop_steps[facing] = (uint32_t)at16(0x80, at) | (uint32_t)at16(0x80, (uint16_t)(at + 2)) << 16;
    }
    for (unsigned d = 0; d < DIRECTIONS; d++)
        direction_steps[d] = direction_step_read((uint16_t)d);
    floor_clearance_word = at16(0x80, 0xD7C4);
    shot_probe_list = data_ref80(0xC9FF);
    k3c_probe_list = data_ref80(0xD282);
    k7d_probe_list = data_ref80(0xD820);
}
