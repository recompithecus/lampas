/*
 * video_tables.c: tables the picture code reads (video_tables.h). Where an upload goes is kept as places in the game's
 * tile sets and maps; where its bytes come from the cartridge, they are in the pool.
 */
#include <stdio.h>
#include <string.h>

#include "data/data.h"
#include "data/pool.h"
#include "data/store.h"
#include "data/video_tables.h"

#define N 256                   /* the values of a byte */
#define QUARTER_SINE_STEPS 64
#define COPY_ENTRIES 256        /* table 0, and table 1 the same 37 entries on */
#define TEXT_PARTS 3
#define TEXT_LAYOUTS 0x80
#define PALETTE_CYCLE_BYTES 0x2000
#define PALETTE_FRAME_BYTES (PALETTE_CYCLE_BYTES - 4)
#define ROTATE_SINES 512
#define PALETTE_COLOURS 16
#define PALETTE_FLAT (N * PALETTE_COLOURS + N)
#define CAMERA_WINDOW_FIELDS 16
#define RANDOM_LIST_BYTES (N + 2)
#define WINDOW_SHAPE_MARGIN 256
#define PICTURE_LISTS 14        /* 0 no list; then the lists the game names */
#define PICTURE_PARTS_KEPT 16   /* the most parts a picture's readers take */

static uint8_t quarter_sines[QUARTER_SINE_STEPS];
static VramCopyEntry copies[COPY_ENTRIES];
static uint8_t palette_sequence_sets[N], palette_sequence_frame_counts[N];
static int16_t mode7_sines[N];
static uint8_t level_palette_counts[N];
static uint8_t level_palette_sets[N][N];
static TextPart text_parts[TEXT_PARTS];
static NumberedUpload numbered_uploads[NUMBERED_UPLOADS + 1];
static DataRef text_layouts[TEXT_LAYOUTS];
static uint16_t palette_cycle_words[PALETTE_CYCLE_BYTES];
static uint8_t palette_frame_bytes[PALETTE_FRAME_BYTES];
static uint16_t palette_frame_words[PALETTE_FRAME_BYTES];
static uint16_t rotate_sines[ROTATE_SINES];
static uint16_t actor_palettes[PALETTE_FLAT], rom_palettes[PALETTE_FLAT];
static ShakeEntry shakes[N];
static WobbleEntry wobbles[N];
static uint8_t health_marks[N];
static uint16_t camera_windows[N][CAMERA_WINDOW_FIELDS];
static uint32_t scroll_speeds[N];
static uint8_t random_lists[N][RANDOM_LIST_BYTES];
static uint32_t colour_bands_count;
static ColourBand colour_bands[N];
static uint8_t iris_radii[N];
static uint16_t iris_centres[N][2];
static uint16_t level_lines[LEVEL_LINE_TABLES][PICTURE_LINES];
static uint8_t text_bands[PICTURE_LINES];
static uint8_t text_band_rows_a[N], text_band_rows_b[N];

/* the window effects' table sets: each set's entries to the first that ends it, that one kept */
typedef struct WindowSet {
    uint32_t count;
    WindowTableEntry *entry;
} WindowSet;

static WindowSet window_sets[N];
static uint16_t window_shape_end;
static uint32_t window_shape_bytes;
static uint8_t *window_shape;

/* the lists of uploads the value sequences' words name */
typedef struct VramList { uint32_t first, count; } VramList;

static uint32_t vram_list_count, vram_record_count;
static VramList *vram_lists;
static VramListRecord *vram_records;

/* the picture lists: per list and picture, its parts */
typedef struct Picture { uint32_t first, count; } Picture;

static Picture pictures[PICTURE_LISTS][N];
static uint32_t picture_part_count;
static PicturePart *picture_part_list;

void video_tables_store(Store *s)
{
    STORE(s, quarter_sines); STORE(s, copies); STORE(s, palette_sequence_sets); STORE(s, palette_sequence_frame_counts);
    STORE(s, mode7_sines); STORE(s, level_palette_counts); STORE(s, level_palette_sets);
    STORE(s, text_parts); STORE(s, numbered_uploads); STORE(s, text_layouts); STORE(s, palette_cycle_words);
    STORE(s, palette_frame_bytes); STORE(s, palette_frame_words); STORE(s, rotate_sines); STORE(s, actor_palettes);
    STORE(s, rom_palettes); STORE(s, shakes); STORE(s, wobbles); STORE(s, health_marks); STORE(s, camera_windows);
    STORE(s, scroll_speeds); STORE(s, random_lists); STORE(s, colour_bands_count); STORE(s, colour_bands);
    STORE(s, iris_radii); STORE(s, iris_centres); STORE(s, level_lines); STORE(s, text_bands);
    STORE(s, text_band_rows_a); STORE(s, text_band_rows_b); STORE(s, window_shape_end);
    for (unsigned set = 0; set < N; set++)
        store_list(s, &window_sets[set].entry, sizeof(WindowTableEntry), &window_sets[set].count);
    store_list(s, &window_shape, 1, &window_shape_bytes);
    store_list(s, &vram_lists, sizeof *vram_lists, &vram_list_count);
    store_list(s, &vram_records, sizeof *vram_records, &vram_record_count);
    STORE(s, pictures);
    store_list(s, &picture_part_list, sizeof *picture_part_list, &picture_part_count);
}

const uint8_t *upload_cart_bytes(UploadSource s) { return pool_ptr(s.at); }

uint8_t quarter_sine_step(unsigned step) { return quarter_sines[step % QUARTER_SINE_STEPS]; }

VramCopyEntry vram_copy_entry(unsigned table, unsigned entry) { return copies[(entry + 37u * table) % COPY_ENTRIES]; }

uint8_t palette_sequence_set(unsigned step) { return palette_sequence_sets[step % N]; }
uint8_t palette_sequence_frames(unsigned step) { return palette_sequence_frame_counts[step % N]; }
int16_t mode7_quarter_sine(unsigned step) { return mode7_sines[step % N]; }

unsigned level_palette_count(uint16_t level) { return level_palette_counts[level & 0xFF]; }
uint8_t level_palette_set(uint16_t level, unsigned i) { return level_palette_sets[level & 0xFF][i % N]; }

TextPart text_part(unsigned part) { return text_parts[part % TEXT_PARTS]; }

NumberedUpload numbered_upload(unsigned number) { return numbered_uploads[number <= NUMBERED_UPLOADS ? number : 0]; }

VramListRecord vram_list_record(DataRef list, unsigned record)
{
    if (list.at < vram_list_count && record < vram_lists[list.at].count)
        return vram_records[vram_lists[list.at].first + record];
    return (VramListRecord){0};
}

DataRef text_layout(uint8_t layout) { return text_layouts[layout & 0x7F]; }
uint8_t text_layout_byte(DataRef at, unsigned i) { return pool8(at.at + i); }
uint16_t text_layout_word(DataRef at, unsigned i) { return pool16(at.at + i); }

uint16_t palette_cycle_script(uint8_t cycle) { return palette_cycle_table16((uint16_t)(cycle * 2u)); }
uint16_t palette_cycle_table16(uint16_t at) { return palette_cycle_words[at % PALETTE_CYCLE_BYTES]; }
uint8_t palette_cycle_frame8(uint16_t at) { return palette_frame_bytes[at % PALETTE_FRAME_BYTES]; }
uint16_t palette_cycle_frame16(uint16_t at) { return palette_frame_words[at % PALETTE_FRAME_BYTES]; }

uint16_t rotate_sine_word(unsigned at) { return rotate_sines[at % ROTATE_SINES]; }

uint16_t actor_palette_colour(uint8_t n, unsigned i) { return actor_palettes[(n * PALETTE_COLOURS + i) % PALETTE_FLAT]; }
uint16_t rom_palette_colour(uint8_t n, unsigned i) { return rom_palettes[(n * PALETTE_COLOURS + i) % PALETTE_FLAT]; }

ShakeEntry shake_entry(uint8_t at) { return shakes[at]; }
WobbleEntry wobble_entry(uint8_t at) { return wobbles[at]; }
uint8_t health_mark_place(uint8_t n) { return health_marks[n]; }

WindowTableEntry window_table_entry(uint8_t set, unsigned i)
{
    return i < window_sets[set].count ? window_sets[set].entry[i] : (WindowTableEntry){0};
}

uint16_t window_shape_last(void) { return window_shape_end; }
uint8_t window_shape_byte(uint16_t at) { return at < window_shape_bytes ? window_shape[at] : 0; }

void window_set_edges(uint8_t set, uint8_t left[PICTURE_LINES], uint8_t right[PICTURE_LINES])
{
    unsigned line = 0;
    uint16_t held = 0;

    for (unsigned i = 0; line < PICTURE_LINES; i++) {
        WindowTableEntry e = window_table_entry(set, i);

        if (!e.count)
            break;
        if (e.count & 0x80)
            fprintf(stderr, "data: window table set %02X has a run of a value each line\n", set);
        held = e.word;
        for (unsigned n = 0; n < (e.count & 0x7Fu) && line < PICTURE_LINES; n++, line++) {
            left[line] = (uint8_t)held;
            right[line] = (uint8_t)(held >> 8);
        }
    }
    for (; line < PICTURE_LINES; line++) {
        left[line] = (uint8_t)held;
        right[line] = (uint8_t)(held >> 8);
    }
}

#define WINDOW_FIRST_VALUE 0xF480   /* where the original kept a two-value set's first value ($7E), and its second after */

void window_set_second(uint8_t set, uint8_t second[PICTURE_LINES])
{
    unsigned line = 0;
    uint8_t held = 0;

    for (unsigned i = 0; line < PICTURE_LINES; i++) {
        WindowTableEntry e = window_table_entry(set, i);

        if (!e.count)
            break;
        if (e.count & 0x80 || (e.word & ~1u) != WINDOW_FIRST_VALUE)
            fprintf(stderr, "data: window table set %02X is not of two values\n", set);
        held = (uint8_t)(e.word & 1);
        for (unsigned n = 0; n < (e.count & 0x7Fu) && line < PICTURE_LINES; n++)
            second[line++] = held;
    }
    while (line < PICTURE_LINES)
        second[line++] = held;
}


uint16_t camera_window_word(uint8_t w, unsigned field) { return camera_windows[w][field % CAMERA_WINDOW_FIELDS]; }
uint32_t scroll_speed(uint8_t s) { return scroll_speeds[s]; }
uint8_t random_list_byte(uint8_t list, unsigned i) { return random_lists[list][i % RANDOM_LIST_BYTES]; }
uint8_t colour_band_count(void) { return (uint8_t)colour_bands_count; }
ColourBand colour_band(unsigned i) { return colour_bands[i % N]; }

unsigned picture_parts(DataRef list, uint8_t picture, PicturePart *parts, unsigned max)
{
    const Picture *p = &pictures[list.at % PICTURE_LISTS][picture];
    unsigned n = max < p->count ? max : p->count;

    for (unsigned i = 0; i < n; i++)
        parts[i] = picture_part_list[p->first + i];
    return n;
}

uint8_t iris_radius(uint8_t iris) { return iris_radii[iris]; }

void iris_centre(uint8_t iris, uint16_t *x, uint16_t *y)
{
    *x = iris_centres[iris][0];
    *y = iris_centres[iris][1];
}

const uint16_t *level_line_values(LevelLineTable table) { return level_lines[table]; }
const uint8_t *text_band_of_line(void) { return text_bands; }
uint8_t text_band_row_a(uint8_t step) { return text_band_rows_a[step]; }
uint8_t text_band_row_b(uint8_t step) { return text_band_rows_b[step]; }

/* a page of text: its first byte the lines, then per line the attribute, the length and the characters; each line's
   place the next word of the list */
unsigned text_page_begin(DataRef *page)
{
    unsigned lines = pool8(page->at);

    page->at++;
    return lines;
}

TextPageLine text_page_line(DataRef *page, DataRef *places)
{
    TextPageLine l;
    uint32_t at = page->at;

    l.at = pool16(places->at);
    places->at += 2;
    l.attribute = pool8(at);
    l.length = pool8(at + 1);
    l.chars = pool_ptr(at + 2);
    page->at = at + 2u + l.length;
    return l;
}
