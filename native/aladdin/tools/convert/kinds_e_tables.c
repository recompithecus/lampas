/* kinds_e_tables.c: decodes data/kinds_e_tables.c's tables from the cartridge (convert.h) */
#include "data/kinds_e_tables.c"
#include "convert.h"

static uint8_t at8(uint16_t addr) { return cart8(cart_offset(0x80, addr)); }

static uint16_t at16(uint16_t addr) { return cart16(cart_offset(0x80, addr)); }

static DataRef ref(uint16_t addr) { return data_ref80(addr); }

/* The streams the game starts (x 0 to $14, a word each at $D725). A stream: its first step's frames, its first run's
   count, the first step; then runs of step words, each run ending in the next run's address (0 none) and count. They
   are copied into one block, each next run named by its place there. */
#define STREAMS_BYTES_X 0x16
#define STREAM_RUNS 64
static void paths_decode(void)
{
    uint16_t links[(STREAMS_BYTES_X / 2) * STREAM_RUNS];
    unsigned count = 0;
    uint16_t lo = 0xFFFF, hi = 0;

    for (unsigned x = 0; x < STREAMS_BYTES_X; x += 2) {
        uint16_t p = at16((uint16_t)(0xD725 + x)), run = (uint16_t)(p + 4);
        unsigned n = (uint8_t)(at8((uint16_t)(p + 1)) - 1);

        if (p < lo)
            lo = p;
        for (unsigned r = 0; r < STREAM_RUNS; r++) {
            uint16_t link = (uint16_t)(run + 2u * (n ? n : 256u)), next = at16(link);
            unsigned k = 0;

            if (link + 3u > hi)
                hi = (uint16_t)(link + 3u);
            while (k < count && links[k] != link)
                k++;
            if (k < count)
                break;                          /* walked before */
            links[count++] = link;
            if (!next)
                break;
            n = at8((uint16_t)(link + 2));
            run = next;
            if (next < lo)
                lo = next;
        }
    }
    path_bytes = (uint32_t)(hi - lo) + 2u;      /* place 0 is no run */
    paths = convert_alloc(path_bytes);
    for (uint32_t i = 2; i < path_bytes; i++)
        paths[i] = at8((uint16_t)(lo + i - 2u));
    for (unsigned k = 0; k < count; k++) {
        uint16_t next = at16(links[k]);
        uint32_t at = (uint32_t)(links[k] - lo) + 2u;

        if (next) {
            uint16_t to = (uint16_t)(next - lo + 2u);

            paths[at] = (uint8_t)to;
            paths[at + 1] = (uint8_t)(to >> 8);
        }
    }
    for (unsigned x = 0; x < STREAMS_BYTES_X; x += 2)
        stream_refs[x].at = (uint32_t)(at16((uint16_t)(0xD725 + x)) - lo) + 2u;
}

static uint16_t stream_speed_at(uint8_t i, int word) { return at16((uint16_t)(0xD71D + i + 2 * word)); }

static uint16_t slide_target_at(uint8_t row, uint8_t index)
{
    uint16_t base = at16((uint16_t)(0xD6D3 + row));

    return at16((uint16_t)(0xD6D3 + base + 2 * index));
}

static uint16_t slide_step_at(unsigned at) { return at16((uint16_t)(0xD6BA + at)); }

void kinds_e_tables_decode(void)
{
    paths_decode();
    k21_picture_list = ref(0x8909);
    k98_picture_list = ref(0x891B);
    k5a_picture_list = ref(0x8915);
    k8f_picture_list = ref(0x890B);
    k73_picture_list = ref(0x8919);
    k31_probe_list = ref(0xD18B);
    k98_probe_list = ref(0xD90A);
    k54_probe_list = ref(0xD3A4);
    k55_probe_list = ref(0xD3AC);
    k56_probe_list = ref(0xD3B4);

    for (unsigned i = 0; i < 256; i++) {
        k2e_beside_xs[i] = at16((uint16_t)(0xD152 + i));
        k2e_beside_ys[i] = at16((uint16_t)(0xD160 + i));
        k35_set_bits[i] = at16((uint16_t)(0xD1B6 + i));
        k3b_ahead_xs[i] = at16((uint16_t)(0xD222 + i));
        k3b_ahead_ys[i] = at16((uint16_t)(0xD224 + i));
        k3b_turns[i] = at8((uint16_t)(0xD232 + i));
        k3b_spot_dirs[i] = at8((uint16_t)(0xD23A + i));
        k3b_spot_turns[i] = at8((uint16_t)(0xD242 + i));
        k2a_reaches[i] = at8((uint16_t)(0xD0A2 + i));
        k2a_speeds[i] = at16((uint16_t)(0xD0A4 + i));
        k2a_legs[i] = at8((uint16_t)(0xD0B0 + i));
        k54_rises[i] = at8((uint16_t)(0xD3A8 + i));
        k55_acrosses[i] = at8((uint16_t)(0xD3B0 + i));
        k97_windows[i] = at16((uint16_t)(0xD8FE + i));
        k28_waves[i] = at8((uint16_t)(0xD07A + i));
        k94_sparks_x[i] = at8((uint16_t)(0xD87C + i));
        k94_sparks_y[i] = at8((uint16_t)(0xD87D + i));
        k_a8_delays[i] = at8((uint16_t)(0xD9A6 + i));
        k58_legs[i] = at8((uint16_t)(0xD3C4 + i));
        k58_directions[i] = at8((uint16_t)(0xD3CA + i));
        k73_touch_dxs[i] = (int16_t)at16((uint16_t)(0xD7B6 + i));
        k73_touch_dys[i] = (int16_t)at16((uint16_t)(0xD7B8 + i));
        for (int w = 0; w < STREAM_WORDS; w++)
            stream_speeds[i][w] = stream_speed_at((uint8_t)i, w);
        for (unsigned row = 0; row < SLIDE_ROWS; row++)
            slide_targets[row][i] = slide_target_at((uint8_t)row, (uint8_t)i);
        follow_waits[i] = at8((uint16_t)(0xD6CB + i));
        sweep_steps[i] = at16((uint16_t)(0xD7B2 + i));
    }
    for (unsigned at = 0; at < SLIDE_STEPS; at++)
        slide_steps[at] = slide_step_at(at);
}
