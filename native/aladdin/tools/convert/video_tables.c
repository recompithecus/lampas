/*
 * video_tables.c: decodes data/video_tables.c's tables (convert.h), and the one reader of the original's video
 * addresses.
 */
#include "data/video_tables.c"
#include <stdio.h>
#include "convert.h"

/* ---- the original's video memory, as the game's art lies in it ----

   The one place a video word address is read: the cartridge's upload tables name where their bytes go by it, and each
   is turned here into the tile set or map it lands in, by what the game keeps there:
     $0000-$3FFF  the layers' tiles (VIDEO_TILES_LOW), 16 words a tile
     $4000-$47FF  BG2's map (VIDEO_MAP_BACK), $4800-$4FFF BG1's (VIDEO_MAP_FRONT): each two screens of 32 x 32 cells
                  side by side, a word a cell
     $5000-$5BFF  the text layer's tiles (VIDEO_TILES_TEXT), 8 words a tile
     $5C00-$5FFF  the text layer's map (VIDEO_MAP_TEXT), 32 x 32
     $6000-$7FFF  the sprites' tiles: the high set's 256-767 (VIDEO_TILES_HIGH; its tile 0 is at $5000)
   and a block of the low or high bytes of map words alone, from $3800: level 7's backdrop picture (VIDEO_MAP_BACK_TALL),
   four screens, two across. The console let one word show in more than one of these (a screen that sets a layer's tiles
   or map elsewhere reads what was written for another); a screen that shows such a second place names it where it
   writes (game/title_task.c, game/genie_screen.c), as the picture gate measured. */

typedef struct VideoRegion {
    uint16_t lo, hi;            /* the words [lo, hi) */
    uint8_t kind, object;       /* VideoPlaceKind, VideoTiles or VideoMap */
    uint16_t base;              /* the word of tile 0 or of the map's first cell */
    uint8_t unit;               /* words a tile; 0 for a map */
    uint8_t across;             /* a map's screens across */
} VideoRegion;

static const VideoRegion word_regions[] = {
    { 0x0000, 0x4000, PLACE_TILES, VIDEO_TILES_LOW, 0x0000, 16, 0 },
    { 0x4000, 0x4800, PLACE_MAP, VIDEO_MAP_BACK, 0x4000, 0, 2 },
    { 0x4800, 0x5000, PLACE_MAP, VIDEO_MAP_FRONT, 0x4800, 0, 2 },
    { 0x5000, 0x5C00, PLACE_TILES, VIDEO_TILES_TEXT, 0x5000, 8, 0 },
    { 0x5C00, 0x6000, PLACE_MAP, VIDEO_MAP_TEXT, 0x5C00, 0, 1 },
    { 0x6000, 0x8000, PLACE_TILES, VIDEO_TILES_HIGH, 0x5000, 16, 0 },
};

static void place_not_made(uint16_t address, uint32_t words, const char *why)
{
    static int told;

    if (!told && !convert_is_quiet()) {
        told = 1;
        fprintf(stderr, "data: an upload of %u to video address %04X is %s; left out\n", words, address, why);
    }
}

static VideoPlaces video_places_of(uint16_t address, uint32_t words, int halves)
{
    VideoPlaces out;
    VideoRegion half_region = { 0x3800, 0x4800, 0, VIDEO_MAP_BACK_TALL, 0x3800, 0, 2 };
    uint32_t at = address, end = (uint32_t)address + words, skip = 0;
    unsigned per = halves ? 1u : 2u;    /* the upload's bytes a word */

    out.count = 0;
    half_region.kind = (uint8_t)(halves == 2 ? PLACE_MAP_HIGH_BYTES : PLACE_MAP_LOW_BYTES);
    while (at < end) {
        const VideoRegion *r = NULL;
        VideoPlace *p;
        uint32_t run;

        if (halves) {
            if (at >= half_region.lo && at < half_region.hi)
                r = &half_region;
        } else {
            for (unsigned i = 0; i < sizeof word_regions / sizeof word_regions[0]; i++)
                if (at >= word_regions[i].lo && at < word_regions[i].hi)
                    r = &word_regions[i];
        }
        if (!r) {
            place_not_made(address, words, "outside the art's places");
            break;
        }
        if (out.count == VIDEO_PLACES_MAX) {
            place_not_made(address, words, "in more places than an upload takes");
            break;
        }
        run = (end < r->hi ? end : r->hi) - at;
        p = &out.at[out.count];
        p->kind = r->kind;
        p->object = r->object;
        p->skip = (uint16_t)skip;
        p->first = p->count = 0;
        p->x = p->y = p->w = p->h = 0;
        if (r->unit) {
            if ((at - r->base) % r->unit || run % r->unit) {
                place_not_made(address, words, "not whole tiles");
                break;
            }
            p->first = (uint16_t)((at - r->base) / r->unit);
            p->count = (uint16_t)(run / r->unit);
        } else {
            uint32_t screen = (at - r->base) >> 10, cell = (at - r->base) & 0x3FF;
            uint32_t screen_left = 0x400 - cell;

            if (run > screen_left)
                run = screen_left;      /* a map's run stops at its screen's end */
            p->x = (uint8_t)(screen % r->across * 32 + (cell & 31));
            p->y = (uint8_t)(screen / r->across * 32 + (cell >> 5));
            if ((cell & 31) || run < 32) {
                p->w = (uint8_t)(run < 32 - (cell & 31) ? run : 32 - (cell & 31));
                p->h = 1;
            } else {
                p->w = 32;
                p->h = (uint8_t)(run / 32);
            }
            run = (uint32_t)p->w * p->h;
        }
        out.count++;
        at += run;
        skip += run * per;
    }
    return out;
}

/* the places `words` words (or with `halves` 1 or 2, `words` low or high bytes) sent to video word address `address`
   go to */
void video_places_into(VideoPlaces *to, uint16_t address, uint32_t words, int halves)
{
    VideoPlaces p = video_places_of(address, words, halves);

    memset(to, 0, sizeof *to);
    to->count = p.count;
    for (unsigned i = 0; i < p.count; i++) {
        VideoPlace *d = &to->at[i];

        d->kind = p.at[i].kind; d->object = p.at[i].object; d->skip = p.at[i].skip;
        d->first = p.at[i].first; d->count = p.at[i].count;
        d->x = p.at[i].x; d->y = p.at[i].y; d->w = p.at[i].w; d->h = p.at[i].h;
    }
}

/* where an upload's bytes are, as the original named them by bank; the cartridge's go to the pool */
static void source_at(UploadSource *s, uint8_t bank, uint16_t addr, uint32_t bytes)
{
    if (bank == 0x7F) {
        s->from = FROM_UNPACKED;
        s->at = addr;
    } else if (bank == 0x7E && addr >= 0xD800 && addr < 0xE000) {
        s->from = FROM_TEXT_MAP;
        s->at = (uint16_t)(addr - 0xD800);
    } else {
        s->from = FROM_CART;
        s->at = pool_ref(cart_offset(bank, addr), bytes);
    }
}

#define VRAM_COPY_BANK 0x80
#define VRAM_COPY_ADDR 0xF197
#define QUARTER_SINE_BANK 0x82
#define QUARTER_SINE_ADDR 0x87D4
#define PALETTE_SEQUENCE_BANK 0x80
#define PALETTE_SEQUENCE_SETS 0xBA6A
#define PALETTE_SEQUENCE_FRAMES 0xBA70
#define VIDEO_BANK_81 0x81
#define MODE7_SINE 0xB3E5
#define LEVEL_PALETTES_BANK 0x80
#define LEVEL_PALETTES_ADDR 0xB812
#define NMI_TABLES_BANK 0x80
#define TEXT_PARTS_ADDR 0xB61B
#define NUMBERED_INDEX_ADDR 0xB62F
#define NUMBERED_ADDR 0xB630
#define TEXT_LAYOUTS_BANK 0x82
#define TEXT_LAYOUTS_ADDR 0xB575
#define TEXT_LAYOUT_BYTES 0x1000
#define PALETTE_CYCLES_BANK 0x84
#define PALETTE_CYCLES_ADDR 0xE000
#define PALETTE_FRAMES_ADDR 0xE004
#define ROTATE_SINES_BANK 0x82
#define ROTATE_SINES_ADDR 0x87D3
#define ACTOR_PALETTES_BANK 0x84
#define ACTOR_PALETTES_ADDR 0xB000
#define ROM_PALETTES_BANK 0x87
#define ROM_PALETTES_ADDR 0xFF40
#define SHAKES_BANK 0x80
#define SHAKES_ADDR 0xBAA3
#define WOBBLES_ADDR 0xBA76
#define HEALTH_MARKS_BANK 0x81
#define HEALTH_MARKS_ADDR 0xF58D
#define WINDOW_TABLES_BANK 0x80
#define WINDOW_TABLE_SETS 0xBCBB
#define WINDOW_SHAPE_BANK 0x82
#define WINDOW_SHAPE_ADDR 0xBBAE
#define WINDOW_SET_ENTRIES 256
#define SCROLL_TABLES_BANK 0x80
#define CAMERA_WINDOWS_ADDR 0xC672
#define SCROLL_SPEEDS_ADDR 0xC6EA
#define RANDOM_LISTS_BANK 0x80
#define RANDOM_LISTS_ADDR 0xDCE7
#define COLOUR_BANDS_BANK 0x80
#define COLOUR_BAND_COUNT_ADDR 0xBA7E
#define COLOUR_BAND_PAIRS_ADDR 0xBA7F
#define PICTURE_LIST_BANK 0x80
#define PICTURE_LIST_WORDS 0x8907   /* the words naming the lists: list id 1 on */
#define IRIS_BANK 0x80
#define IRIS_RADII_ADDR 0xDB87
#define IRIS_CENTRES_ADDR 0xDB89
#define LEVEL_LINES_BANK 0x80
#define TEXT_BANDS_BANK 0x80
#define TEXT_BANDS_TABLE 0xCEEF
#define TEXT_BANDS_BUFFER 0x1C9E
#define TEXT_BAND_ROWS_A 0xCF87
#define TEXT_BAND_ROWS_B 0xCF8B
#define VRAM_LIST_RECORDS 64

static uint8_t lp8(uint16_t at) { return cart8(cart_offset(LEVEL_PALETTES_BANK, (uint16_t)(LEVEL_PALETTES_ADDR + at))); }
static uint8_t palette_sequence_read(uint16_t addr, unsigned step) { return cart8(cart_offset(PALETTE_SEQUENCE_BANK, (uint16_t)(addr + step))); }
static uint16_t palette16_read(uint8_t bank, uint16_t addr, unsigned at) { return cart16(cart_offset(bank, (uint16_t)(addr + 2u * at))); }

/* ---- the lists of uploads ---- */

static uint16_t vram_list_words[4096];
static uint32_t vram_lists_room, vram_records_room;

DataRef vram_list_ref(uint16_t word)
{
    uint32_t at = cart_offset(NMI_TABLES_BANK, word);
    VramList *l;
    DataRef r;

    for (r.at = 0; r.at < vram_list_count; r.at++)
        if (vram_list_words[r.at] == word)
            return r;
    if (vram_list_count == 4096)
        convert_die("too many lists of uploads");
    vram_list_words[vram_list_count] = word;
    vram_lists = convert_grow(vram_lists, &vram_lists_room, vram_list_count + 1, sizeof *vram_lists);
    l = &vram_lists[vram_list_count++];
    l->first = vram_record_count;
    l->count = 0;
    for (unsigned i = 0; i < VRAM_LIST_RECORDS; i++) {
        uint32_t e = at + 8u * i;
        VramListRecord *v;

        vram_records = convert_grow(vram_records, &vram_records_room, vram_record_count + 1, sizeof *vram_records);
        v = &vram_records[vram_record_count++];
        memset(v, 0, sizeof *v);
        v->bytes = cart16(e + 5);
        v->more = cart8(e + 7);
        video_places_into(&v->to, cart16(e), v->bytes / 2u, 0);
        source_at(&v->source, cart8(e + 4), cart16(e + 2), v->bytes);
        l->count++;
        if (!v->more)
            break;
    }
    return r;
}

/* ---- the picture lists: the list, its words and the parts are all read with the data bank $80 (the traces read
   $80:8909, $80:890F, $80:8911, $80:891B), a picture to its end (a part whose next byte is $FF) ---- */

static uint32_t picture_room;

static void picture_decode(Picture *to, uint16_t y)
{
    uint16_t step = 0;

    to->first = picture_part_count;
    to->count = 0;
    while (to->count < PICTURE_PARTS_KEPT) {
        uint32_t at = cart_offset(PICTURE_LIST_BANK, y);
        PicturePart *p;

        picture_part_list = convert_grow(picture_part_list, &picture_room, picture_part_count + 1, sizeof *p);
        p = &picture_part_list[picture_part_count++];
        memset(p, 0, sizeof *p);
        to->count++;
        p->address = cart16(at);
        p->bytes = cart16(cart_offset(PICTURE_LIST_BANK, (uint16_t)(y + 3)));
        source_at(&p->source, cart8(cart_offset(PICTURE_LIST_BANK, (uint16_t)(y + 2))), cart16(at), p->bytes);
        p->tiles_on = (int16_t)((int16_t)step / 16);    /* the original's 16-bit address: a step past $7FFF goes back */
        y = (uint16_t)(y + 5);
        if (cart8(cart_offset(PICTURE_LIST_BANK, y)) == 0xFF)
            break;
        step = cart16(cart_offset(PICTURE_LIST_BANK, y));
        y = (uint16_t)(y + 2);
    }
}

static void pictures_decode(void)
{
    picture_part_count = 0;
    for (unsigned id = 0; id < PICTURE_LISTS; id++) {
        uint16_t list = id ? cart16(cart_offset(PICTURE_LIST_BANK, (uint16_t)(PICTURE_LIST_WORDS + 2u * (id - 1)))) : 0;

        for (unsigned picture = 0; picture < N; picture++)
            picture_decode(&pictures[id][picture], cart16(cart_offset(PICTURE_LIST_BANK, (uint16_t)(list + 2u * picture))));
    }
}

DataRef picture_list_ref(uint16_t addr)
{
    DataRef r = { (uint32_t)(addr - PICTURE_LIST_WORDS) / 2u + 1u };

    if (addr < PICTURE_LIST_WORDS || (addr - PICTURE_LIST_WORDS) % 2 || r.at >= PICTURE_LISTS)
        convert_die("a picture list's word is not one of the lists'");
    return r;
}

/* A per-line table's runs (each a count: its low 7 bits the lines, 0 meaning 128, bit 7 a value for each line, else
   one for them all; 0 ends) and their values, `bytes` each, low byte first: each line's value, the last held to the
   bottom */
static void table_lines(uint32_t at, unsigned bytes, uint16_t value[PICTURE_LINES])
{
    unsigned line = 0;
    uint16_t held = 0;

    while (line < PICTURE_LINES) {
        uint8_t count = cart8(at++);
        unsigned lines = count & 0x7F ? count & 0x7Fu : 0x80u;

        if (!count)
            break;
        for (unsigned n = 0; n < lines && line < PICTURE_LINES; n++) {
            if (n == 0 || count & 0x80) {
                held = bytes == 2 ? cart16(at) : cart8(at);
                at += bytes;
            }
            value[line++] = held;
        }
    }
    while (line < PICTURE_LINES)
        value[line++] = held;
}

static void nmi_tables_decode(void)
{
    for (unsigned i = 0; i < TEXT_PARTS; i++) {
        uint8_t y = cart8(cart_offset(NMI_TABLES_BANK, (uint16_t)(TEXT_PARTS_ADDR + i)));
        uint32_t e = cart_offset(NMI_TABLES_BANK, (uint16_t)(TEXT_PARTS_ADDR + y));

        text_parts[i].from = (uint16_t)(cart16(e + 2) - 0xD800);    /* in bank $7E, from the text map's start */
        text_parts[i].bytes = cart16(e + 4);
        video_places_into(&text_parts[i].to, cart16(e), text_parts[i].bytes / 2u, 0);
    }
    for (unsigned n = 1; n <= NUMBERED_UPLOADS; n++) {
        uint8_t x = cart8(cart_offset(NMI_TABLES_BANK, (uint16_t)(NUMBERED_INDEX_ADDR + n)));
        uint32_t e = cart_offset(NMI_TABLES_BANK, (uint16_t)(NUMBERED_ADDR + x));
        uint8_t mode = cart8(e + 3), reg = cart8(e + 4);
        NumberedUpload *u = &numbered_uploads[n];

        u->bytes = (uint16_t)(cart8(e + 8) | cart8(e + 9) << 8);
        source_at(&u->source, cart8(e + 7), cart16(e + 5), u->bytes);
        video_places_into(&u->to, cart16(e + 1), mode == 1 ? u->bytes / 2u : u->bytes, mode == 1 ? 0 : reg == 0x19 ? 2 : 1);
    }
}

static void window_tables_decode(void)
{
    for (unsigned set = 0; set < N; set++) {
        static WindowTableEntry e[WINDOW_SET_ENTRIES];

        memset(e, 0, sizeof e);
        WindowSet *w = &window_sets[set];
        unsigned n = 0;

        while (n < WINDOW_SET_ENTRIES) {
            uint16_t first = cart16(cart_offset(WINDOW_TABLES_BANK, (uint16_t)(WINDOW_TABLE_SETS + set)));
            uint32_t at = cart_offset(WINDOW_TABLES_BANK, (uint16_t)(WINDOW_TABLE_SETS + (uint16_t)(first + 3u * n)));

            e[n].count = cart8(at);
            e[n].word = cart16(at + 1);
            if (!e[n++].count)
                break;
        }
        w->entry = convert_alloc(n * sizeof *w->entry);
        for (unsigned i = 0; i < n; i++)
            w->entry[i] = e[i];
        w->count = n;
    }
    window_shape_end = cart16(cart_offset(WINDOW_SHAPE_BANK, WINDOW_SHAPE_ADDR));
    window_shape_bytes = (unsigned)window_shape_end + 2u + WINDOW_SHAPE_MARGIN;
    window_shape = convert_alloc(window_shape_bytes);
    for (unsigned at = 0; at < window_shape_bytes; at++)
        window_shape[at] = cart8(cart_offset(WINDOW_SHAPE_BANK, (uint16_t)(WINDOW_SHAPE_ADDR + at)));
}

static void text_bands_decode(void)
{
    uint32_t at = cart_offset(TEXT_BANDS_BANK, TEXT_BANDS_TABLE);
    unsigned line = 0;
    uint8_t held = 0;

    /* runs of a count (bit 7: the next band each line) and the band's place in the buffer */
    while (line < PICTURE_LINES) {
        uint8_t count = cart8(at);
        unsigned lines = count & 0x7F ? count & 0x7Fu : 0x80u, first = (uint16_t)(cart16(at + 1) - TEXT_BANDS_BUFFER);

        if (!count)
            break;
        for (unsigned n = 0; n < lines && line < PICTURE_LINES; n++) {
            held = (uint8_t)(count & 0x80 ? first + n : first);
            text_bands[line++] = held;
        }
        at += 3;
    }
    while (line < PICTURE_LINES)
        text_bands[line++] = held;
}

void video_tables_decode(void)
{
    static const struct { uint16_t address; uint8_t bytes; } line_tables[LEVEL_LINE_TABLES] = {
        [LEVEL6_LAYERS_LINES] = { 0xB99E, 1 }, [LEVEL11_MODE_LINES] = { 0xB9C3, 1 },
        [LEVEL11_BG3_Y_LINES] = { 0xB9CA, 2 }, [LEVEL11_LAYERS_LINES] = { 0xB9D4, 1 },
    };

    for (unsigned step = 0; step < QUARTER_SINE_STEPS; step++)
        quarter_sines[step] = cart8(cart_offset(QUARTER_SINE_BANK, QUARTER_SINE_ADDR) + 2u * step);
    vram_list_count = vram_record_count = 0;
    pictures_decode();
    for (unsigned i = 0; i < COPY_ENTRIES; i++) {
        uint32_t e = cart_offset(VRAM_COPY_BANK, (uint16_t)(VRAM_COPY_ADDR + 7u * i));
        uint16_t words = cart16(e + 5);

        copies[i].from = cart16(e);
        copies[i].bytes = (uint16_t)(2u * words);
        convert_quiet(i >= VRAM_COPIES);
        video_places_into(&copies[i].to, cart16(e + 3), words, 0);
        convert_quiet(0);
    }
    nmi_tables_decode();
    for (unsigned l = 0; l < TEXT_LAYOUTS; l++)
        {
            uint32_t at = cart_offset(TEXT_LAYOUTS_BANK, cart16(cart_offset(TEXT_LAYOUTS_BANK, (uint16_t)(TEXT_LAYOUTS_ADDR + l))));
            uint32_t room = 0x8000u - (at & 0x7FFFu);

            text_layouts[l].at = pool_ref(at, room < TEXT_LAYOUT_BYTES ? room : TEXT_LAYOUT_BYTES);
        }
    for (unsigned at = 0; at < PALETTE_CYCLE_BYTES; at++)
        palette_cycle_words[at] = cart16(cart_offset(PALETTE_CYCLES_BANK, (uint16_t)(PALETTE_CYCLES_ADDR + at)));
    for (unsigned at = 0; at < PALETTE_FRAME_BYTES; at++) {
        palette_frame_bytes[at] = cart8(cart_offset(PALETTE_CYCLES_BANK, (uint16_t)(PALETTE_FRAMES_ADDR + at)));
        palette_frame_words[at] = cart16(cart_offset(PALETTE_CYCLES_BANK, (uint16_t)(PALETTE_FRAMES_ADDR + at)));
    }
    for (unsigned i = 0; i < N; i++) {
        uint8_t b = (uint8_t)i;
        uint32_t e;

        palette_sequence_sets[i] = palette_sequence_read(PALETTE_SEQUENCE_SETS, i);
        palette_sequence_frame_counts[i] = palette_sequence_read(PALETTE_SEQUENCE_FRAMES, i);
        mode7_sines[i] = (int16_t)cart16(cart_offset(VIDEO_BANK_81, (uint16_t)(MODE7_SINE + 2u * i)));
        level_palette_counts[i] = lp8(lp8((uint16_t)i));
        for (unsigned s = 0; s < N; s++)
            level_palette_sets[i][s] = lp8((uint16_t)(lp8((uint16_t)i) + 1u + s));
        e = cart_offset(SHAKES_BANK, (uint16_t)(SHAKES_ADDR + b));
        shakes[i] = (ShakeEntry){ cart8(e), cart8(e + 1), cart8(e + 2), cart8(e + 3) };
        e = cart_offset(SHAKES_BANK, (uint16_t)(WOBBLES_ADDR + b));
        wobbles[i] = (WobbleEntry){ cart8(e), cart8(e + 1), cart8(e + 2), cart8(e + 3) };
        health_marks[i] = cart8(cart_offset(HEALTH_MARKS_BANK, (uint16_t)(HEALTH_MARKS_ADDR + b)));
        for (unsigned f = 0; f < CAMERA_WINDOW_FIELDS; f++)
            camera_windows[i][f] = cart16(cart_offset(SCROLL_TABLES_BANK, (uint16_t)(CAMERA_WINDOWS_ADDR + b + f)));
        e = cart_offset(SCROLL_TABLES_BANK, (uint16_t)(SCROLL_SPEEDS_ADDR + b));
        scroll_speeds[i] = (uint32_t)cart16(e) | (uint32_t)cart16(e + 2) << 16;
        for (unsigned r = 0; r < RANDOM_LIST_BYTES; r++)
            {
                uint16_t list = cart16(cart_offset(RANDOM_LISTS_BANK, (uint16_t)(RANDOM_LISTS_ADDR + 2u * b)));

                random_lists[i][r] = cart8(cart_offset(RANDOM_LISTS_BANK, (uint16_t)(RANDOM_LISTS_ADDR + list + r)));
            }
        {
            uint32_t at = cart_offset(COLOUR_BANDS_BANK, (uint16_t)(COLOUR_BAND_PAIRS_ADDR + 2 * i));
            uint8_t value = cart8(at + 1);

            colour_bands[i] = (ColourBand){ cart8(at), (uint8_t)(value & 0x1F), (uint8_t)(value >> 5) };
        }
        iris_radii[i] = cart8(cart_offset(IRIS_BANK, (uint16_t)(IRIS_RADII_ADDR + b)));
        e = cart_offset(IRIS_BANK, (uint16_t)(IRIS_CENTRES_ADDR + (uint8_t)(b << 2)));
        iris_centres[i][0] = cart16(e);
        iris_centres[i][1] = cart16(e + 2);
        text_band_rows_a[i] = cart8(cart_offset(TEXT_BANDS_BANK, (uint16_t)(TEXT_BAND_ROWS_A + b)));
        text_band_rows_b[i] = cart8(cart_offset(TEXT_BANDS_BANK, (uint16_t)(TEXT_BAND_ROWS_B + b)));
    }
    colour_bands_count = cart8(cart_offset(COLOUR_BANDS_BANK, COLOUR_BAND_COUNT_ADDR));
    window_tables_decode();
    for (unsigned at = 0; at < ROTATE_SINES; at++)
        rotate_sines[at] = cart16(cart_offset(ROTATE_SINES_BANK, (uint16_t)(ROTATE_SINES_ADDR + at)));
    for (unsigned at = 0; at < PALETTE_FLAT; at++) {
        actor_palettes[at] = palette16_read(ACTOR_PALETTES_BANK, ACTOR_PALETTES_ADDR, at);
        rom_palettes[at] = palette16_read(ROM_PALETTES_BANK, ROM_PALETTES_ADDR, at);
    }
    for (unsigned t = 0; t < LEVEL_LINE_TABLES; t++)
        table_lines(cart_offset(LEVEL_LINES_BANK, line_tables[t].address), line_tables[t].bytes, level_lines[t]);
    text_bands_decode();
}
