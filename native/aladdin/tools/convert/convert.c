/* convert.c: convert.h's image, pool and game.dat writer */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "convert.h"
#include "data/store.h"
#include "video/view.h"

View view;                              /* the data's readers name it; no decoder reads it */

static const uint8_t *image;
static int quiet, placed;               /* placed: the pool is laid out (the second pass) */
static Ranges pool_ranges;
static jmp_buf failed;

uint32_t cart_offset(uint8_t bank, uint16_t addr) { return ((uint32_t)(bank & 0x7F) << 15 | (addr & 0x7FFFu)) % CART_SIZE; }
uint8_t cart8(uint32_t offset) { return image[offset % CART_SIZE]; }
uint16_t cart16(uint32_t offset) { return (uint16_t)(cart8(offset) | cart8(offset + 1) << 8); }

void convert_die(const char *why)
{
    fprintf(stderr, "convert: %s\n", why);
    longjmp(failed, 1);
}

void convert_quiet(int on) { quiet = on; }
int convert_is_quiet(void) { return quiet || !placed; }

void *convert_alloc(size_t bytes)
{
    void *p = calloc(1, bytes ? bytes : 1);

    if (!p)
        convert_die("no memory");
    return p;
}

void *convert_grow(void *p, uint32_t *room, uint32_t need, size_t elem)
{
    uint32_t was = *room;

    if (need <= was)
        return p;
    *room = need * 2 + 64;
    p = realloc(p, *room * elem);
    if (!p)
        convert_die("no memory");
    memset((uint8_t *)p + was * elem, 0, (*room - was) * elem);
    return p;
}

void ranges_add(Ranges *r, uint32_t at, uint32_t bytes)
{
    if (at >= CART_SIZE)
        at %= CART_SIZE;
    if (!bytes)
        bytes = 1;
    if (bytes > CART_SIZE - at)
        bytes = CART_SIZE - at;
    r->range = convert_grow(r->range, &r->room, r->count + 1, sizeof *r->range);
    r->range[r->count].at = at;
    r->range[r->count].end = at + bytes;
    r->range[r->count++].to = 0;
}

static int by_start(const void *a, const void *b)
{
    const struct Range *x = a, *y = b;

    return x->at < y->at ? -1 : x->at > y->at ? 1 : x->end < y->end ? -1 : x->end > y->end;
}

void ranges_build(Ranges *r)
{
    uint32_t n = 0;

    qsort(r->range, r->count, sizeof *r->range, by_start);
    for (uint32_t i = 0; i < r->count; i++) {
        if (n && r->range[i].at <= r->range[n - 1].end) {
            if (r->range[i].end > r->range[n - 1].end)
                r->range[n - 1].end = r->range[i].end;
        } else {
            r->range[n++] = r->range[i];
        }
    }
    r->count = n;
    r->bytes = 0;
    for (uint32_t i = 0; i < n; i++) {
        r->range[i].to = r->bytes;
        r->bytes += r->range[i].end - r->range[i].at;
    }
}

uint32_t ranges_at(const Ranges *r, uint32_t at)
{
    uint32_t lo = 0, hi = r->count;

    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;

        if (at < r->range[mid].at)
            hi = mid;
        else if (at >= r->range[mid].end)
            lo = mid + 1;
        else
            return r->range[mid].to + (at - r->range[mid].at);
    }
    return 0;
}

void ranges_copy(const Ranges *r, uint32_t base, uint8_t *out)
{
    for (uint32_t i = 0; i < r->count; i++)
        for (uint32_t at = r->range[i].at; at < r->range[i].end; at++)
            out[r->range[i].to + at - r->range[i].at] = cart8(base + at);
}

uint32_t pool_ref(uint32_t at, uint32_t bytes)
{
    at %= CART_SIZE;
    if (placed)
        return ranges_at(&pool_ranges, at);
    ranges_add(&pool_ranges, at, bytes);
    return 0;
}

DataRef data_ref80(uint16_t addr)
{
    DataRef r;

    if (addr >= 0x8907 && addr <= 0x891F && (addr - 0x8907) % 2 == 0)
        return picture_list_ref(addr);
    r.at = pool_ref(cart_offset(0x80, addr), 0x200);
    return r;
}

static void decode_all(void)
{
    /* video_tables first: it empties the lists of uploads that game_tables adds to */
    video_tables_decode();
    actor_tables_decode();
    actor_a_tables_decode();
    kinds_b_tables_decode();
    kinds_c_tables_decode();
    kinds_d_tables_decode();
    kinds_e_tables_decode();
    player_tables_decode();
    game_tables_decode();
    level_tables_decode();
    level_maps_decode();
    graphics_decode();
    mode7_screens_decode();            /* from the unpacked sets */
    scroll_tables_decode();
    parallax_tables_decode();
    system_tables_decode();
    input_tables_decode();
    sound_tables_decode();
}

uint8_t *aladdin_convert(const uint8_t *rom_image, size_t *bytes)
{
    static const struct { const char *name; void (*store)(Store *); } tables[] = {
#define SECTION(n) { #n, n##_store },
#include "data/sections.def"
#undef SECTION
    };
    enum { TABLES = sizeof tables / sizeof tables[0] };
    GameDataHead head = { GAME_DATA_MAGIC, GAME_DATA_VERSION, 0, TABLES };
    GameDataEntry entry[TABLES];
    Store out = { 0, 0, 0, 1 };
    uint8_t *file;

    image = rom_image;
    if (setjmp(failed))
        return NULL;
    placed = 0;
    pool_ranges.count = 0;
    pool_ref(0, 0x400);                 /* a DataRef of 0 (a record's cleared word) reads the image's start */
    decode_all();
    ranges_build(&pool_ranges);
    data_pool_bytes = pool_ranges.bytes;
    data_pool = convert_alloc(data_pool_bytes);
    ranges_copy(&pool_ranges, 0, data_pool);
    placed = 1;
    decode_all();

    memset(entry, 0, sizeof entry);
    store_raw(&out, &head, sizeof head);
    store_raw(&out, entry, sizeof entry);
    for (unsigned i = 0; i < TABLES; i++) {
        uint8_t zero[8] = { 0 };

        store_raw(&out, zero, (8 - out.len % 8) % 8);
        strncpy(entry[i].name, tables[i].name, SECTION_NAME - 1);
        entry[i].offset = (uint32_t)out.len;
        tables[i].store(&out);
        entry[i].bytes = (uint32_t)out.len - entry[i].offset;
    }
    file = out.bytes;
    head.bytes = (uint32_t)out.len;
    memcpy(file, &head, sizeof head);
    memcpy(file + sizeof head, entry, sizeof entry);
    *bytes = out.len;
    return file;
}
