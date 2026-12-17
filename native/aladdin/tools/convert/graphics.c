/* graphics.c: decodes data/graphics.c's tables (convert.h) */
#include "data/graphics.c"
#include <stdlib.h>
#include "convert.h"

/* PaletteLoad's table at $84:C000: 98 entries of 6 bytes (where the colours are, from $84:C000; how many words; the
   byte offset in the palette), then the colours. The original's sums are kept to 16 bits in bank $84. */
#define PALETTE_LOADS_BANK 0x84
#define PALETTE_LOADS_ADDR 0xC000

static uint16_t palette_entry(uint8_t set, unsigned field)
{
    return cart16(cart_offset(PALETTE_LOADS_BANK, (uint16_t)(PALETTE_LOADS_ADDR + 6u * set + 2u * field)));
}

static void palette_loads_decode(void)
{
    for (unsigned set = 0; set < PALETTE_SETS; set++) {
        PaletteLoadSet *p = &palette_loads[set];
        unsigned n;

        p->count = palette_entry((uint8_t)set, 1);
        p->first = (uint8_t)(palette_entry((uint8_t)set, 2) >> 1);
        n = p->count ? p->count : 0x10000u;
        for (unsigned i = 0; i < n && i < PALETTE_COLOURS; i++)
            p->colour[i] = cart16(cart_offset(PALETTE_LOADS_BANK,
                                              (uint16_t)(PALETTE_LOADS_ADDR + palette_entry((uint8_t)set, 0) + 2u * i)));
    }
}

/* the original's group count for a length in bytes: rounded up, in 16 bits */
static uint16_t groups_of(uint16_t length)
{
    return (uint16_t)(((uint16_t)(length + 7u) & 0xFFF8u) >> 3);
}

/* the graphics blob: each piece unpacked, appended once (a piece the same as one already there is that one) */
static GraphicsRef *blob_refs;
static uint32_t blob_ref_count, blob_ref_room, blob_room;

static GraphicsRef blob_add(const uint8_t *bytes, uint32_t length)
{
    GraphicsRef r;

    for (uint32_t i = 0; i < blob_ref_count; i++)
        if (blob_refs[i].length == length && !memcmp(graphics_blob + blob_refs[i].at, bytes, length))
            return blob_refs[i];
    r.at = graphics_blob_bytes;
    r.length = length;
    graphics_blob = convert_grow(graphics_blob, &blob_room, graphics_blob_bytes + length + 1, 1);
    memcpy(graphics_blob + graphics_blob_bytes, bytes, length);
    graphics_blob_bytes += length;
    blob_refs = convert_grow(blob_refs, &blob_ref_room, blob_ref_count + 1, sizeof *blob_refs);
    blob_refs[blob_ref_count++] = r;
    return r;
}

/* the original's unpack, UnpackGroup: `groups` groups of a flag byte and a fill byte, then a byte for each set flag bit;
   a group's 8 bytes take, from bit 7 down, the next of those bytes for a set bit and the fill byte for a clear one.
   Returns the bytes it made (8 a group), from the cartridge at `at`. */
static void unpack_groups(uint32_t at, uint16_t groups, uint8_t *out)
{
    uint32_t n = 0;

    for (uint16_t g = 0; g < groups; g++) {
        uint8_t flags = cart8(at++), fill = cart8(at++);

        for (int i = 0; i < 8; i++, flags = (uint8_t)(flags << 1))
            out[n++] = flags & 0x80 ? cart8(at++) : fill;
    }
}

/* the packed stream at the original's bank and address, unpacked */
static GraphicsRef unpacked_ref(uint8_t bank, uint16_t addr, uint16_t groups)
{
    uint8_t *bytes = convert_alloc(8u * groups);
    GraphicsRef r;

    unpack_groups(cart_offset(bank, addr), groups, bytes);
    r = blob_add(bytes, 8u * groups);
    free(bytes);
    return r;
}

/* LevelGraphicsLoad's table at $80:DF98: per level a word, its list's offset from $DF98. A list: a count byte, then
   7-byte parts (source offset, bank, length in bytes, VRAM address) from the byte after it; then a count byte, then
   5-byte parts (source offset, bank, length) from the byte after it. */
#define LEVEL_GFX_BANK 0x80
#define LEVEL_GFX_ADDR 0xDF98

static uint16_t level_list(uint16_t level) { return cart16(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + 2u * level))); }
static uint8_t lg8(uint16_t at) { return cart8(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + at))); }
static uint16_t lg16(uint16_t at) { return cart16(cart_offset(LEVEL_GFX_BANK, (uint16_t)(LEVEL_GFX_ADDR + at))); }

static void level_graphics_decode(void)
{
    for (uint16_t level = 0; level < LEVEL_GRAPHICS; level++) {
        LevelGraphics *l = &level_graphics[level];
        uint16_t list = level_list(level), kept, kept_count;
        uint32_t length = 0;
        uint8_t *bytes;

        l->vram_count = lg8(list);
        l->vram = convert_alloc(l->vram_count * sizeof *l->vram);
        for (unsigned i = 0; i < l->vram_count; i++) {
            uint16_t e = (uint16_t)(list + 7u * i);
            LevelVramStored *p = &l->vram[i];
            uint16_t groups;

            p->bytes = lg16((uint16_t)(e + 4));
            groups = groups_of(p->bytes);
            p->graphics = unpacked_ref(lg8((uint16_t)(e + 3)), lg16((uint16_t)(e + 1)), groups);
            video_places_into(&p->to, lg16((uint16_t)(e + 6)), p->bytes / 2u, 0);
        }
        /* with no parts to video memory the original ends there and keeps none */
        kept = (uint16_t)(list + 7u * l->vram_count);
        kept_count = l->vram_count ? lg8((uint16_t)(kept + 1)) : 0;
        for (unsigned i = 0; i < kept_count; i++)
            length += 8u * groups_of(lg16((uint16_t)(kept + 5u * i + 5)));
        bytes = convert_alloc(length);
        for (unsigned i = 0, at = 0; i < kept_count; i++) {
            uint16_t e = (uint16_t)(kept + 5u * i);
            uint16_t groups = groups_of(lg16((uint16_t)(e + 5)));

            unpack_groups(cart_offset(lg8((uint16_t)(e + 4)), lg16((uint16_t)(e + 2))), groups, bytes + at);
            at += 8u * groups;
        }
        l->kept = blob_add(bytes, length);
        free(bytes);
    }
}

/* UnpackSetBegin's table at $80:F039: 7 bytes a set (where it goes in bank $7F, source offset, bank, length in bytes) */
#define UNPACK_SETS_BANK 0x80
#define UNPACK_SETS_ADDR 0xF039

static void unpack_sets_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint32_t e = cart_offset(UNPACK_SETS_BANK, (uint16_t)(UNPACK_SETS_ADDR + 7u * set));
        UnpackSetStored *u = &unpack_sets[set];

        u->to = cart16(e);
        /* from set 50 the bytes are not sets */
        u->graphics = unpacked_ref(cart8(e + 4), cart16(e + 2), set < UNPACK_SETS ? groups_of(cart16(e + 5)) : 0);
    }
}

/* AnimSetGraphicsUnpack: a word per set at $82:AC18 + set * 2, its entry's offset from $82:AC58; an entry is the length
   (low 14 bits), the source offset and the bank, then the actors' variant bytes at +5. */
#define ANIM_GFX_BANK 0x82
#define ANIM_GFX_ENTRIES 0xAC18
#define ANIM_GFX_PARTS 0xAC58

static uint16_t anim_entry(uint8_t set) { return cart16(cart_offset(ANIM_GFX_BANK, (uint16_t)(ANIM_GFX_ENTRIES + 2u * set))); }

static void anim_graphics_decode(void)
{
    for (unsigned set = 0; set < 256; set++) {
        uint32_t e = cart_offset(ANIM_GFX_BANK, (uint16_t)(ANIM_GFX_PARTS + anim_entry((uint8_t)set)));
        AnimSetStored *a = &anim_graphics[set];

        a->length = cart16(e);
        a->graphics = unpacked_ref(cart8(e + 4), cart16(e + 2), (uint16_t)((a->length & 0x3FFFu) >> 3));
        for (unsigned v = 0; v < VARIANTS; v++) {
            /* the original's long sum: $82:AC5D + (the entry's offset + the variant, in 16 bits) */
            uint32_t at = ((uint32_t)ANIM_GFX_BANK << 16 | (ANIM_GFX_PARTS + 5u)) + (uint16_t)(anim_entry((uint8_t)set) + v);

            anim_variants[set][v] = cart8(cart_offset((uint8_t)(at >> 16), (uint16_t)at));
        }
    }
}

void graphics_decode(void)
{
    graphics_blob_bytes = 0;            /* made again for the second pass */
    blob_ref_count = 0;
    palette_loads_decode();
    level_graphics_decode();
    unpack_sets_decode();
    anim_graphics_decode();
}
