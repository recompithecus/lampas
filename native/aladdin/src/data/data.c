/*
 * data.c: game.dat, loaded once: the game's tables and streams, extracted from the player's own cartridge
 * (tools/convert, run by tools/extract_assets.py or the builder) and read here into data/'s tables.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nshvc/nshvc.h"
#include "data/data.h"
#include "data/store.h"

static void fail(const char *why)
{
    fprintf(stderr, "game.dat %s: run tools/extract_assets.py on your cartridge\n", why);
    exit(1);
}

static void read_all(nshvc_asset a, uint8_t *to, size_t bytes)
{
    size_t got = 0;
    uint32_t n;

    while (got < bytes && (n = nshvc_asset_read(a, to + got, (uint32_t)(bytes - got))) != 0)
        got += n;
    if (got != bytes)
        fail("is cut short");
}

void data_load(void)
{
    static const struct { const char *name; void (*store)(Store *); } tables[] = {
#define SECTION(n) { #n, n##_store },
#include "data/sections.def"
#undef SECTION
    };
    nshvc_asset a = nshvc_asset_open("game.dat");
    GameDataHead head;
    uint8_t *file;

    if (!a.id)
        fail("is not in the game's package");
    read_all(a, (uint8_t *)&head, sizeof head);
    if (head.magic != GAME_DATA_MAGIC || head.version != GAME_DATA_VERSION || head.bytes < sizeof head ||
        head.sections > (head.bytes - sizeof head) / sizeof(GameDataEntry))
        fail("is not this game's");
    file = malloc(head.bytes);
    if (!file)
        fail("does not fit in memory");
    memcpy(file, &head, sizeof head);
    read_all(a, file + sizeof head, head.bytes - sizeof head);
    nshvc_asset_close(a);
    for (size_t i = 0; i < sizeof tables / sizeof tables[0]; i++) {
        Store s = { 0, 0, 0, 0 };

        for (uint32_t k = 0; k < head.sections; k++) {
            GameDataEntry e;

            memcpy(&e, file + sizeof head + k * sizeof e, sizeof e);
            if (strncmp(e.name, tables[i].name, SECTION_NAME) == 0 && e.offset <= head.bytes &&
                e.bytes <= head.bytes - e.offset) {
                s.bytes = file + e.offset;
                s.cap = e.bytes;
            }
        }
        if (!s.bytes)
            fail("lacks a section");
        tables[i].store(&s);
        if (s.len != s.cap)
            fail("has a section of another size");
    }
    free(file);
}
