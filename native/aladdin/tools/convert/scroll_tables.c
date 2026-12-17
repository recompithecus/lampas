/* scroll_tables.c: decodes data/scroll_tables.c's tables from the cartridge (convert.h) */
#include "data/scroll_tables.c"
#include "convert.h"

#define SCROLL_BANK 0x80

#define LAYER_SETUP_ADDR 0xC648

#define EDGE_START_ADDR 0xC656

#define DRAW_STEP_ADDR 0xC666

#define SIDE_EDGE_ADDR 0xC66A

#define SIDE_EDGE_BIT_ADDR 0xC66E

static uint8_t s8(uint16_t a) { return cart8(cart_offset(SCROLL_BANK, a)); }

static uint16_t s16(uint16_t a) { return cart16(cart_offset(SCROLL_BANK, a)); }

static LayerSetupEntry layer_setup_read(unsigned layer)
{
    uint16_t e = (uint16_t)(LAYER_SETUP_ADDR + 7u * layer);
    LayerSetupEntry l = { 0 };

    l.map_base_high = s8(e);
    l.tilemap_base_high = s8((uint16_t)(e + 1));
    l.tilemap_mask = s16((uint16_t)(e + 2));
    l.screen_flip_high = s8((uint16_t)(e + 4));
    l.column_length = s8((uint16_t)(e + 5));
    l.row_length = s8((uint16_t)(e + 6));
    return l;
}

static int16_t edge_start_read(unsigned edge, unsigned y) { return (int16_t)s16((uint16_t)(EDGE_START_ADDR + 4u * edge + 2u * y)); }

static int16_t draw_step_read(unsigned side) { return (int16_t)s16((uint16_t)(DRAW_STEP_ADDR + 2u * side)); }

static uint8_t side_edge_read(unsigned side) { return (uint8_t)(s8((uint16_t)(SIDE_EDGE_ADDR + side)) / 10u); }

static uint8_t side_edge_bit_read(unsigned side) { return s8((uint16_t)(SIDE_EDGE_BIT_ADDR + side)); }

void scroll_tables_decode(void)
{
    for (unsigned i = 0; i < SCROLL_ENTRIES; i++) {
        layer_setups[i] = layer_setup_read(i);
        edge_starts[i][0] = edge_start_read(i, 0);
        edge_starts[i][1] = edge_start_read(i, 1);
        draw_steps[i] = draw_step_read(i);
        side_edges[i] = side_edge_read(i);
        side_edge_bits[i] = side_edge_bit_read(i);
    }
}
