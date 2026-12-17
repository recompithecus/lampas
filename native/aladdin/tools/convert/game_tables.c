/* game_tables.c: decodes data/game_tables.c's tables from the cartridge (convert.h) */
#include "data/game_tables.c"
#include <stdlib.h>
#include "convert.h"

#define OPENING_AT (&(const StoryAt){ 0xDA9D, 0xDAA9, 0xDAAF, 0xDAB5, 0xDABB })

#define ENDING_AT (&(const StoryAt){ 0xDB3F, 0xDB4B, 0xDB51, 0xDB57, 0xDB5D })

static uint8_t at8(uint8_t bank, uint16_t addr) { return cart8(cart_offset(bank, addr)); }

static uint16_t at16(uint8_t bank, uint16_t addr) { return cart16(cart_offset(bank, addr)); }

static uint16_t story_frames_read(const StoryAt *s, unsigned scene)
{
    return at16(0x80, (uint16_t)(s->frames_addr + 2 * scene));
}

static OpeningScene story_scene_read(const StoryAt *s, unsigned scene)
{
    OpeningScene c;

    c.gfx_set = at8(0x80, (uint16_t)(s->gfx_addr + scene));
    c.copy = (uint8_t)(at8(0x80, (uint16_t)(s->copy_addr + scene)) / 7);
    c.palette = at8(0x80, (uint16_t)(s->palette_addr + scene));
    return c;
}

static OpeningActor story_actor_read(const StoryAt *s, unsigned entry)
{
    uint16_t at = (uint16_t)(s->actors_addr + 6 * entry);
    OpeningActor a;

    a.kind = at8(0x80, at);
    a.spawn_byte = at8(0x80, (uint16_t)(at + 1));
    a.x = at16(0x80, (uint16_t)(at + 2));
    a.y = at16(0x80, (uint16_t)(at + 4));
    return a;
}

static void story_decode(Story *s, const StoryAt *a)
{
    for (unsigned i = 0; i < ENTRIES; i++) {
        s->frames[i] = story_frames_read(a, i);
        s->scenes[i] = story_scene_read(a, i);
        s->actors[i] = story_actor_read(a, i);
    }
}

static const uint16_t genie_lamp_addr[GENIE_LAMP_FIELDS] = {
    0xDA73, 0xDA77, 0xDA79, 0xDA7B, 0xDA7D, 0xDA7F, 0xDA83, 0xDA87, 0xDA8B
};

static uint8_t genie_slot_start_at(unsigned slot) { return at8(0x80, (uint16_t)(0xDA64 + slot)); }

static uint8_t genie_slot_end_at(unsigned slot) { return at8(0x80, (uint16_t)(0xDA6B + slot)); }

static uint8_t genie_pointer_end_at(unsigned slot) { return at8(0x80, (uint16_t)(0xDA8F + slot)); }

static uint8_t genie_prize_bound_at(unsigned i) { return at8(0x80, (uint16_t)(0xDA96 + i)); }

static uint8_t genie_lamp_at(unsigned phase, GenieLamp field)
{
    return at8(0x80, (uint16_t)(genie_lamp_addr[field] + phase));
}

static uint8_t menu_line_layout_at(unsigned choice) { return at8(0x80, (uint16_t)(0xCE25 + choice)); }

static uint16_t menu_mark_place_at(unsigned choice) { return (uint16_t)(at16(0x80, (uint16_t)(0xCE28 + 2 * choice)) / 2); }

static uint8_t story_list_at(unsigned set) { return at8(0x80, (uint16_t)(0xFD8D + set)); }

static TileQuarter tile_quarter_at(unsigned quarter)
{
    uint16_t at = (uint16_t)(0xBA46 + 8u * quarter);
    TileQuarter q = { 0 };

    q.vram_offset = (int16_t)at16(0x80, at);
    q.place = (uint8_t)(at16(0x80, (uint16_t)(at + 2)) / 2);
    return q;
}

/* the ending's text, in bank $A5: a page's lines' places and the page: its first byte the lines, then per line the
   attribute, the length (0: 256) and the characters */
static void ending_page_decode(unsigned i)
{
    uint32_t page = cart_offset(0xA5, at16(0xA5, (uint16_t)(0xE0AE + i)));
    uint32_t places = cart_offset(0xA5, at16(0xA5, (uint16_t)(0xE433 + i)));
    unsigned lines = cart8(page) ? cart8(page) : 256;
    uint32_t end = page + 1;

    for (unsigned l = 0; l < lines && end < page + 0x1000; l++)
        end += 2u + (cart8(end + 1) ? cart8(end + 1) : 256u);
    ending_pages[i].at = pool_ref(page, end - page);
    ending_places[i].at = pool_ref(places, 2u * lines);
}

/* the story's texts, in bank $A5: each a byte stream to a 0 (game/story_text.c's codes: $FB then a word, $FC and $FD
   then a byte) */
static void story_texts_decode(void)
{
    Ranges kept = { 0 };
    uint32_t bank = cart_offset(0xA5, 0x8000);

    for (unsigned i = 0; i < ENTRIES; i++) {
        uint32_t start = at16(0x80, (uint16_t)(0xFD8D + i)) & 0x7FFFu, at = start;

        while (at < start + 0x1000 && at < 0x7FFD && cart8(bank + at) != 0) {
            uint8_t c = cart8(bank + at);

            at += c == 0xFB ? 3u : c == 0xFC || c == 0xFD ? 2u : 1u;
        }
        ranges_add(&kept, bank + start, at + 1 - start);
    }
    ranges_build(&kept);
    story_text_bytes = kept.bytes;
    story_text = convert_alloc(kept.bytes);
    ranges_copy(&kept, 0, story_text);
    for (unsigned i = 0; i < ENTRIES; i++)
        story_starts[i] = (uint16_t)ranges_at(&kept, bank + (at16(0x80, (uint16_t)(0xFD8D + i)) & 0x7FFFu));
    free(kept.range);
}

/* the story cards, in bank $80: the lists by part at $D9F3 and the texts by number at $F3BB (a word each). A list's
   commands as game/story_card.c runs them: 0 a screen (set, copy, palette, song, again while the song is 0), 2 a text
   by number, 4 the end, 6 a part's fade, 8 the ending. A text: per line its place (a word) and attribute, then the
   characters to 0 or $FF; $FE then a word, a wait; $FC or $FD ends it. */
#define CARD_PARTS 16
#define CARD_BANK_AT(a) (cart_offset(0x80, 0x8000) + ((a) & 0x7FFFu))

static uint32_t card_text_bytes(uint16_t start)
{
    uint32_t t = start;

    while (t < start + 0x1000u) {
        t += 2;                                 /* the line's place; t is at its attribute */
        for (;;) {
            uint8_t c = cart8(CARD_BANK_AT(++t));

            if (c == 0xFE)
                t += 2;
            else if (c == 0 || c >= 0xFC || t >= start + 0x1000u)
                break;
        }
        if (cart8(CARD_BANK_AT(t)) == 0xFC || cart8(CARD_BANK_AT(t)) == 0xFD)
            break;
        t++;
    }
    return t + 1 - start;
}

static void cards_decode(void)
{
    Ranges kept = { 0 };
    uint8_t walked_list[CARD_PARTS] = { 0 }, walked_text[ENTRIES] = { 0 };

    for (unsigned part = 1; part < CARD_PARTS; part++) {
        uint16_t start = at16(0x80, (uint16_t)(0xD9F3 + 2u * part)), p = start;

        for (unsigned step = 0; step < 64; step++) {
            uint8_t cmd = cart8(CARD_BANK_AT(p));

            if (cmd == 0) {
                unsigned again = 0;

                do
                    p = (uint16_t)(p + 4);
                while (cart8(CARD_BANK_AT(p)) == 0 && ++again < 16);
                p++;
            } else if (cmd == 2) {
                uint8_t n = cart8(CARD_BANK_AT(p + 1));
                uint16_t text = at16(0x80, (uint16_t)(0xF3BB + 2u * n));

                ranges_add(&kept, CARD_BANK_AT(text), card_text_bytes(text));
                walked_text[n] = 1;
                p = (uint16_t)(p + 2);
            } else if (cmd == 6) {
                p++;
            } else {
                break;
            }
        }
        ranges_add(&kept, CARD_BANK_AT(start), (uint32_t)(uint16_t)(p - start) + 2u);
        walked_list[part] = 1;
    }
    ranges_build(&kept);
    card_bytes = kept.bytes;
    card = convert_alloc(kept.bytes);
    ranges_copy(&kept, 0, card);
    for (unsigned i = 0; i < ENTRIES; i++) {
        card_lists[i] = i < CARD_PARTS && walked_list[i]
                        ? (uint16_t)ranges_at(&kept, CARD_BANK_AT(at16(0x80, (uint16_t)(0xD9F3 + 2u * i)))) : 0;
        card_texts[i] = walked_text[i] ? (uint16_t)ranges_at(&kept, CARD_BANK_AT(at16(0x80, (uint16_t)(0xF3BB + 2u * i)))) : 0;
    }
    free(kept.range);
}

/* the level's value sequences: by number (3 bytes an entry, at $80:CA17; the levels' set-ups name 0 to $2D) a length
   and the list's place in bank $80; an entry is the frames and a word naming a list of uploads */
static void sequences_decode(void)
{
    memset(sequence_lists, 0, sizeof sequence_lists);
    memset(sequence_entries, 0, sizeof sequence_entries);
    for (unsigned id = 0; id < SEQUENCE_LISTS; id++) {
        unsigned number = 3 * id;
        uint8_t length = at8(0x80, (uint16_t)(0xCA17 + number));
        uint16_t list = at16(0x80, (uint16_t)(0xCA17 + number + 1));

        sequence_lists[number].length = length;
        sequence_lists[number].list.at = id;
        for (unsigned i = 0; i < ENTRIES; i++) {
            if (i && (i >= length || (i % 3 && !(i >= 0x83 && (i - 0x83) % 3 == 0))))
                continue;
            sequence_entries[id][i].frames = cart8(CARD_BANK_AT(list + i));
            sequence_entries[id][i].vram_list = vram_list_ref(cart16(CARD_BANK_AT(list + i + 1u)));
        }
    }
}

void game_tables_decode(void)
{
    story_decode(&opening, OPENING_AT);
    story_decode(&ending, ENDING_AT);
    kind93_picture_list = data_ref80(0x891F);
    kind72_picture_list = data_ref80(0x890D);
    behaviour_first_metatiles = pool_ref(cart_offset(0x9C, 0x8000), METATILE_BANK_BYTES);

    for (unsigned i = 0; i < ENTRIES; i++) {
        uint32_t wipe = cart_offset(0x80, (uint16_t)(0xDB91 + i));

        kind72_flag_table[i] = at8(0x80, (uint16_t)(0xD6B3 + i));
        ending_wipe[i] = (uint32_t)cart16(wipe) | (uint32_t)cart16(wipe + 2) << 16;
        ending_scroll[i] = (int16_t)at16(0x80, (uint16_t)(0xDB92 + i));
        ending_countdown[i] = at16(0x80, (uint16_t)(0xDB99 + 2 * i));
        ending_hold[i] = at8(0x80, (uint16_t)(0xDBB3 + i));
        ending_page_decode(i);
        genie_slot_starts[i] = genie_slot_start_at(i);
        genie_slot_ends[i] = genie_slot_end_at(i);
        genie_pointer_ends[i] = genie_pointer_end_at(i);
        genie_prize_bounds[i] = genie_prize_bound_at(i);
        for (unsigned f = 0; f < GENIE_LAMP_FIELDS; f++)
            genie_lamps[f][i] = genie_lamp_at(i, (GenieLamp)f);
        menu_layouts[i] = menu_line_layout_at(i);
        menu_places[i] = menu_mark_place_at(i);
        last_stages[i] = at8(0x80, (uint16_t)(0xCE2E + i));
        story_lists[i] = story_list_at(i);
        tile_quarters[i] = tile_quarter_at(i);
    }
    story_texts_decode();
    cards_decode();
    sequences_decode();
    for (unsigned i = 0; i < 8; i++) {
        tile_walls[i] = at8(0x80, (uint16_t)(0xBF0A + i)) != 0;
        tile_floors[i] = at8(0x80, (uint16_t)(0xBF12 + i)) != 0;
        tile_softs[i] = at8(0x80, (uint16_t)(0xBF1A + i)) != 0;
        tile_kinds[i] = at8(0x80, (uint16_t)(0xBF22 + i));
    }
    for (unsigned i = 0; i < BEHAVIOURS; i++) {
        behaviour_first[i] = at8(0x82, (uint16_t)(0xE000 + i));
        behaviour_others[i] = at8(0x82, (uint16_t)(0xF000 + i));
    }
}
