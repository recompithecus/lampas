/* actor_tables.c: decodes data/actor_tables.c's tables from the cartridge (convert.h) */
#include "data/actor_tables.c"
#include "convert.h"

/* ---- placements: by level a word at $82:8A7A, the list's offset from
   there; at it a count byte, then 6-byte entries. Every level a byte can
   name is decoded at load; a level past them (no caller has one) is read
   as the original read it ---- */
#define PLACEMENT_BANK 0x82

#define PLACEMENT_LISTS 0x8A7A

static uint8_t at8(uint8_t bank, uint16_t addr) { return cart8(cart_offset(bank, addr)); }

static uint16_t at16(uint8_t bank, uint16_t addr) { return cart16(cart_offset(bank, addr)); }

static uint32_t at24(uint8_t bank, uint16_t addr)
{
    uint32_t o = cart_offset(bank, addr);
    return (uint32_t)cart8(o) | (uint32_t)cart8(o + 1) << 8 | (uint32_t)cart8(o + 2) << 16;
}

static uint16_t placement_list_at(uint16_t level)
{
    return (uint16_t)(PLACEMENT_LISTS + at16(PLACEMENT_BANK, (uint16_t)(PLACEMENT_LISTS + 2u * level)));
}

static uint8_t placement_read_count(uint16_t level)
{
    return at8(PLACEMENT_BANK, placement_list_at(level));
}

static Placement placement_read(uint16_t level, unsigned n)
{
    uint16_t e = (uint16_t)(placement_list_at(level) + 1u + 6u * n);
    Placement p;

    p.kind = at8(PLACEMENT_BANK, e);
    p.byte = at8(PLACEMENT_BANK, (uint16_t)(e + 1));
    p.x_word = at16(PLACEMENT_BANK, (uint16_t)(e + 2));
    p.y_word = at16(PLACEMENT_BANK, (uint16_t)(e + 4));
    return p;
}

static void placements_decode(void)
{
    for (unsigned level = 0; level < PLACEMENT_LEVELS; level++) {
        unsigned n = placement_read_count((uint16_t)level);
        Placement *list = convert_alloc(n * sizeof *list);

        for (unsigned i = 0; i < n; i++)
            list[i] = placement_read((uint16_t)level, i);
        placements[level].count = (uint8_t)n;
        placements[level].list = list;
    }
}

static void anim_sets_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint16_t entry = (uint16_t)(0x8000 + 3u * set);
        uint32_t o = cart_offset((uint8_t)(0xA6 + at8(0xA6, (uint16_t)(entry + 2))),
                                 (uint16_t)(at16(0xA6, entry) + 0x8000));
        uint16_t at = (uint16_t)(0xC000 + at16(0xA5, (uint16_t)(0xC000 + 2u * set)));

        anim_sets[set] = at8(0x81, (uint16_t)(0xEF6F + set));
        set_picture_bytes[set] = cart16(o);
        set_pictures[set] = pool_ref(o + 2, set_picture_bytes[set] + 4u);    /* a list running past its bank goes on in the next */
        set_table_words[set] = (uint16_t)(at16(0xA5, at) / 2 + 1);
        set_tables[set] = pool_ref(cart_offset(0xA5, (uint16_t)(at + 2)), 2u * set_table_words[set] + 4u);
    }
}

static uint32_t vector_x_at(uint16_t v)
{
    return (uint32_t)at8(0x82, (uint16_t)(0xC000 + v)) | (uint32_t)at8(0x82, (uint16_t)(0xC409 + v)) << 8
         | (uint32_t)at8(0x82, (uint16_t)(0xC812 + v)) << 16;
}

static uint32_t vector_y_at(uint16_t v)
{
    return (uint32_t)at8(0x82, (uint16_t)(0xCC1B + v)) | (uint32_t)at8(0x82, (uint16_t)(0xD024 + v)) << 8
         | (uint32_t)at8(0x82, (uint16_t)(0xD42D + v)) << 16;
}

static void vectors_decode(void)
{
    for (unsigned at = 0; at < 256; at++)
        vector_firsts[at] = at16(0x80, (uint16_t)(0xBBB9 + at));
    for (uint16_t v = 0; v < VECTORS; v++) {
        vectors_x[v] = vector_x_at(v);
        vectors_y[v] = vector_y_at(v);
    }
}

/* ---- motion ---- */

/*
 * The creating, motion, spawning and view tables, decoded once (actor_tables_decode, at data_load). The game keeps a byte offset
 * into each table in its records (the original's index); every offset a byte can hold is decoded, so a reader is an
 * array index and gives exactly the original's value for any offset.
 */
static void vectors_decode(void);

static void story_decode(void)
{
    for (unsigned at = 0; at < 256; at++) {
        Kind95Hops h;

        k95_flights[at] = at8(0x80, (uint16_t)(0xD8F6 + at));
        k96_waits[at] = at8(0x80, (uint16_t)(0xD8FC + at));
        h.pose = at8(0x80, (uint16_t)(0xD8B6 + at));
        h.delay = at8(0x80, (uint16_t)(0xD8BA + at));
        h.count = at8(0x80, (uint16_t)(0xD8BE + at));
        h.up_frames = at8(0x80, (uint16_t)(0xD8C2 + 2u * at));
        h.up_speed = at8(0x80, (uint16_t)(0xD8C3 + 2u * at));
        h.down_frames = at8(0x80, (uint16_t)(0xD8CA + 2u * at));
        h.down_speed = at8(0x80, (uint16_t)(0xD8CB + 2u * at));
        k95_hop_sets[at] = h;
    }
}

static void story_decode(void);

void actor_tables_decode(void)
{
    for (unsigned at = 0; at < 256; at++) {
        MotionPreset m = { 0 };
        ViewBox b;

        speed_x_table[at] = at24(0x80, (uint16_t)(0xBAAB + at));
        speed_y_table[at] = at24(0x80, (uint16_t)(0xBB20 + at));
        speed_triple_table[at] = at24(0x80, (uint16_t)(0xD8D2 + at));
        /* seven tables of a byte per preset: speed x high, middle, fraction; speed y high, middle, fraction; gravity */
        m.speed_x = (uint32_t)at8(0x80, (uint16_t)(0xC059 + at)) | (uint32_t)at8(0x80, (uint16_t)(0xBFCC + at)) << 8
                  | (uint32_t)at8(0x80, (uint16_t)(0xBF3F + at)) << 16;
        m.speed_y = (uint32_t)at8(0x80, (uint16_t)(0xC200 + at)) | (uint32_t)at8(0x80, (uint16_t)(0xC173 + at)) << 8
                  | (uint32_t)at8(0x80, (uint16_t)(0xC0E6 + at)) << 16;
        m.gravity = at8(0x80, (uint16_t)(0xC28D + at));
        motion_presets[at] = m;
        spawn_x_table[at] = at16(0x80, (uint16_t)(0xDBBB + at));
        spawn_y_table[at] = at16(0x80, (uint16_t)(0xDC51 + at));
        b.x_off = at16(0x80, (uint16_t)(0xBA02 + at));
        b.x_span = at16(0x80, (uint16_t)(0xBA04 + at));
        b.y_off = at16(0x80, (uint16_t)(0xBA06 + at));
        b.y_span = at16(0x80, (uint16_t)(0xBA08 + at));
        view_boxes[at] = b;

        setup_classes[at] = at8(0x82, (uint16_t)(0xB000 + at));
        graphics_bytes[at] = (uint16_t)(at16(0x82, (uint16_t)(0xAC58 + at16(0x82, (uint16_t)(0xAC18 + 2u * at)))) & 0x3FFF);
        slot_looks[at] = at16(0x82, (uint16_t)(0xAC06 + 2u * at));
        escorts[at] = at8(0x80, (uint16_t)(0xB79E + at));
    }
    placements_decode();
    anim_sets_decode();
    vectors_decode();
    story_decode();
}
