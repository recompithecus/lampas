/* kinds_d_tables.c: decodes data/kinds_d_tables.c's tables from the cartridge (convert.h) */
#include "data/kinds_d_tables.c"
#include "convert.h"

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(0x80, addr)); }

static uint16_t at16(uint16_t addr) { return cart16(cart_offset(0x80, addr)); }

static DataRef ref(uint16_t addr) { return data_ref80(addr); }


static uint16_t k5c_path_x_at(uint16_t path, uint8_t at) { return at16((uint16_t)(path + at)); }

static uint8_t k5c_path_kind_at(uint16_t path, uint8_t at) { return at8((uint16_t)(path + at + 2u)); }

static bool k5c_path_end_at(uint16_t path, uint8_t at) { return at8((uint16_t)(path + at)) == 0xFF; }

static uint16_t k47_turn_from_at(unsigned zone) { return at16((uint16_t)(0xD2F8 + 6 * zone)); }

static uint16_t k47_turn_to_at(unsigned zone) { return at16((uint16_t)(0xD2FA + 6 * zone)); }

static uint32_t k47_dip_rate_at(unsigned rising)
{
    uint16_t at = (uint16_t)(0xD2ED + 3 * rising);

    return (uint32_t)at8(at) | (uint32_t)at8((uint16_t)(at + 1)) << 8 | (uint32_t)at8((uint16_t)(at + 2)) << 16;
}

static void k47_course_step_at(unsigned direction, uint8_t x[3], uint8_t y[3])
{
    uint16_t at = (uint16_t)(0xD304 + 8 * direction);

    for (unsigned i = 0; i < 3; i++) {
        x[i] = at8((uint16_t)(at + i));
        y[i] = at8((uint16_t)(at + 3 + i));
    }
}

void kinds_d_tables_decode(void)
{
    k30_probe_list = ref(0xD17A);
    k20_probe_list = ref(0xD05A);
    k20_picture_list = ref(0x890F);
    k5c_picture_list = ref(0x890B);
    k87_probe_list = ref(0xD852);
    k87_child_probe_list = ref(0xD856);
    k08_probe_list = ref(0xCF8F);
    k08_picture_list = ref(0x8909);
    k53_probe_list = ref(0xD38C);
    k69_probe_list = ref(0xD657);
    ka5_probe_list = ref(0xD984);

    for (unsigned i = 0; i < 256; i++) {
        PlatformBox b;
        uint16_t box = (uint16_t)(0xD2D9 + i);

        k30_mark_bits[i] = at8((uint16_t)(0xD182 + i));
        k30_fall_motions[i] = at8((uint16_t)(0xD188 + i));
        k20_ahead[i] = (int16_t)at16((uint16_t)(0xD062 + i));
        k5c_paths[i] = at16((uint16_t)(0xD428 + 2u * i));
        k5c_speed_limits[i] = at16((uint16_t)(0xD408 + i));
        k5c_speed_steps[i] = at8((uint16_t)(0xD408 + i + 2u));
        k5d_heights_offsets[i] = at8((uint16_t)(0xD4A8 + i));
        k5d_heights[i] = at16((uint16_t)(0xD4A8 + i));
        k87_shake[i] = (int16_t)at16((uint16_t)(0xD84C + at8((uint16_t)(0xD843 + i))));
        k87_child_waits[i] = at8((uint16_t)(0xD859 + i));
        k08_steps_x[i] = at16((uint16_t)(0xCFF4 + i));
        k08_steps_y[i] = at16((uint16_t)(0xD010 + i));
        k08_jump_motions[i] = at8((uint16_t)(0xD054 + i));
        ka4_shakes[i] = at16((uint16_t)(0xD972 + 2u * i));
        k53_held_xs[i] = (int16_t)at16((uint16_t)(0xD394 + 4u * i));
        k53_held_ys[i] = (int16_t)at16((uint16_t)(0xD396 + 4u * i));
        k6a_pauses[i] = at8((uint16_t)(0xD65B + i));
        ka7_places_x[i] = at16((uint16_t)(0xD99E + 4u * i));
        ka7_places_y[i] = at16((uint16_t)(0xD9A0 + 4u * i));
        ka5_places_x[i] = at16((uint16_t)(0xD988 + 2u * i));
        ka5_heights[i] = at8((uint16_t)(0xD98E + i));
        b.x_off = at16(box);
        b.width = at16((uint16_t)(box + 2));
        b.y_off = at16((uint16_t)(box + 4));
        b.height = at16((uint16_t)(box + 6));
        b.top_off = at16((uint16_t)(box + 8));
        k47_boxes[i] = b;
    }
    for (unsigned p = 0; p < K5C_PATHS; p++)
        for (unsigned i = 0; i < 256; i++) {
            k5c_points[p].x[i] = k5c_path_x_at(k5c_paths[p], (uint8_t)i);
            k5c_points[p].kind[i] = k5c_path_kind_at(k5c_paths[p], (uint8_t)i);
            k5c_points[p].end[i] = k5c_path_end_at(k5c_paths[p], (uint8_t)i);
        }
    k47_zone_count = at8(0xD2F7);
    for (unsigned z = 0; z < K47_ZONES; z++) {
        k47_zones_from[z] = k47_turn_from_at(z);
        k47_zones_to[z] = k47_turn_to_at(z);
    }
    for (unsigned w = 0; w < K47_WAYS; w++) {
        k47_dip_rates[w] = k47_dip_rate_at(w);
        k47_course_step_at(w, k47_steps_x[w], k47_steps_y[w]);
    }
}
