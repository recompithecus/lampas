/*
 * convert.h: the game's data, decoded from the player's cartridge into game.dat (the sections of src/data/store.h).
 * This is the one place the original's banks, addresses and video addresses are read; the game is built with none of
 * it. tools/extract_assets.py and the builder both compile these files, so both write the same bytes.
 */
#ifndef ALADDIN_CONVERT_H
#define ALADDIN_CONVERT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "data/data.h"
#include "data/pool.h"
#include "data/video_tables.h"

#define CART_SIZE 0x140000u
#define METATILE_BANK_BYTES 0x10010u    /* a bank's metatiles or block tiles, as far as a 16-bit index reads */

/* game.dat (made with malloc) from the cartridge's image, its code left out (tools/assets.csv's ranges); NULL and a
   message on stderr when it cannot be */
uint8_t *aladdin_convert(const uint8_t *image, size_t *bytes);

/* the image: LoROM, bank $80 + n's $8000-$FFFF at n * $8000 */
uint32_t cart_offset(uint8_t bank, uint16_t addr);
uint8_t cart8(uint32_t offset);
uint16_t cart16(uint32_t offset);

/* `bytes` of the image from `at`, kept in the pool: their place there. Ranges that overlap or touch stay together. */
uint32_t pool_ref(uint32_t at, uint32_t bytes);
/* the word an actor keeps naming a list in bank $80: a picture list's, else a probe list's address */
DataRef data_ref80(uint16_t addr);
DataRef picture_list_ref(uint16_t addr);
DataRef vram_list_ref(uint16_t word);
void video_places_into(VideoPlaces *to, uint16_t address, uint32_t words, int halves);

/* ranges of one stretch of the image gathered into one block of their own (the story's texts, whose places the game
   keeps in 16 bits) */
typedef struct Ranges { uint32_t count, room; struct Range { uint32_t at, end, to; } *range; uint32_t bytes; } Ranges;
void ranges_add(Ranges *r, uint32_t at, uint32_t bytes);
void ranges_build(Ranges *r);
uint32_t ranges_at(const Ranges *r, uint32_t at);       /* 0 when not kept */
void ranges_copy(const Ranges *r, uint32_t base, uint8_t *out);   /* the kept bytes of the image from `base` */

void *convert_alloc(size_t bytes);      /* zeroed */
void *convert_grow(void *p, uint32_t *room, uint32_t need, size_t elem);   /* zeroed past the old room */
void convert_die(const char *why);
void convert_quiet(int on);             /* the reports of places not made, held for a table's entries past its end */
int convert_is_quiet(void);

void actor_tables_decode(void);
void actor_a_tables_decode(void);
void kinds_b_tables_decode(void);
void kinds_c_tables_decode(void);
void kinds_d_tables_decode(void);
void kinds_e_tables_decode(void);
void player_tables_decode(void);
void game_tables_decode(void);
void video_tables_decode(void);
void level_tables_decode(void);
void level_maps_decode(void);
void graphics_decode(void);
void mode7_screens_decode(void);
void scroll_tables_decode(void);
void parallax_tables_decode(void);
void system_tables_decode(void);
void input_tables_decode(void);
void sound_tables_decode(void);

#endif
