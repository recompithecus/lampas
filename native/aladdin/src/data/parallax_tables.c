
/*
 * parallax_tables.c: the tables the parallax reads, decoded once: the band
 * sets' counts and their edges (parallax_tables.h), by the byte offset the
 * parallax names them with.
 */
#include "data/data.h"
#include "data/pool.h"
#include "data/store.h"

#include "data/parallax_tables.h"

#define BAND_OFFSETS 0x400      /* the byte offsets decoded; past them the bytes are read as the original's */


static uint16_t band_counts[BAND_OFFSETS];  /* a set's bands times 2, by the set's byte offset */

static uint16_t band_edges[BAND_OFFSETS];   /* the edges' words, by byte offset */

uint16_t band_set_count2(uint16_t set)
{
    return band_counts[set % BAND_OFFSETS];
}

uint16_t band_edge_word(uint16_t at)
{
    return band_edges[at % BAND_OFFSETS];
}

/* this file's section of game.dat (store.h) */
void parallax_tables_store(Store *s)
{
    STORE(s, band_counts);
    STORE(s, band_edges);
}
