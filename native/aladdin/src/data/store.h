/*
 * store.h: game.dat's sections. Each file of data/ names its tables once, in its <name>_store function; the same
 * function writes them (tools/convert) and reads them back (data_load). A section is its file's tables one after
 * another, as they lie in memory (little-endian, fixed-width fields).
 */
#ifndef ALADDIN_DATA_STORE_H
#define ALADDIN_DATA_STORE_H

#include <stddef.h>
#include <stdint.h>

#define GAME_DATA_MAGIC 0x44474C41u     /* "ALGD" */
#define GAME_DATA_VERSION 3u
#define SECTION_NAME 16

/* game.dat's head: then `sections` entries, then the sections' bytes (each at a multiple of 8) */
typedef struct GameDataHead { uint32_t magic, version, bytes, sections; } GameDataHead;
typedef struct GameDataEntry { char name[SECTION_NAME]; uint32_t offset, bytes; } GameDataEntry;

typedef struct Store {
    uint8_t *bytes;
    size_t len, cap;            /* reading: len is where it is, cap the section's size */
    int saving;
} Store;

void store_raw(Store *s, void *p, size_t n);
/* an array whose length the data gives: *count elements of `elem` bytes at *p (made when reading) */
void store_list(Store *s, void *p_to_array, size_t elem, uint32_t *count);
#define STORE(s, x) store_raw((s), &(x), sizeof (x))

#define SECTION(name) void name##_store(Store *s);
#include "data/sections.def"
#undef SECTION

#endif
