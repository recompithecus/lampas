/*
 * slot_gfx.h: the sprite palette and graphics slots past the original's four
 * (docs/aladdin/native/VIEW.md, stage V10).
 *
 * The original gives each live class 2 kind (or class 4 actor) a slot: sprite
 * palettes 4 to 7 and the sprite tiles $100, $140, $180, $1C0. A view larger
 * than 256 x 224 starts with ceil(4 * w * h / (256 * 224)) slots and opens one
 * more whenever a kind finds none free (Jeff, decision 1: any number of sprite
 * palettes), so no placement fails there for want of one. Slot 5 and up have
 * a sprite palette of their own (slot s: sprite palette s + 3, entries
 * 256 + 16 (s - 5), which g.palette holds from entry 256 on) and a 64-tile range
 * of their own in tile sets of their own (video_slot_tiles, 16 slots a set), not in the
 * original's 1,024-tile set, whose tiles past 512 are the backgrounds' wrap.
 *
 * A look (Actor.look, g.kind_look) is 32 bits: the low 16 are the original's
 * (tile base in bits 0-8, sprite palette in bits 9-11, bit 15 loaded); bits
 * 16 up are the slot's number when it is 5 or more, else 0. An actor of such a
 * slot draws its tiles from the slot's range and, while its palette bits are
 * 7 (what the slot's look has), the slot's palette; effects that put another
 * palette in the bits (a flash) show that one, as in the original.
 */
#ifndef ALADDIN_VIDEO_SLOT_GFX_H
#define ALADDIN_VIDEO_SLOT_GFX_H

#include <stdint.h>

#define SLOTS_STD 4             /* the original's */
#define SLOTS_MAX 1028          /* the most: the slot tiles' numbers are 16 bits (64 x 1,024 of them), a view's sides are 4,096 at most */
#define SLOT_TILES 64           /* the sprite tiles of a slot */
#define SLOT_SET_SLOTS 16       /* the slots past the four in one tile set (1,024 tiles); a run of 2 or 3 slots is not split across sets */
#define SLOT_PALETTE_BITS 0x0E00 /* a look's palette bits, 7 for an actor in the slot's own palette */
#define SLOT_OWN_PALETTE 7      /* a sprite palette of 7: an actor in the slot's own palette */
#define PALETTE_ENTRIES (256 + 16 * (SLOTS_MAX - SLOTS_STD))  /* g.palette: the SNES's 256, then the slots' */

unsigned slots_open_now(void);               /* the slots opened (the snapshot saves it) */
void slots_adopt(unsigned open);             /* and puts it back */
unsigned slots_count(void);                 /* the slots open now: 4 at 256 x 224; in a larger view, from 4 scaled by its area, more as needed */
int slots_grow(unsigned count);             /* in a larger view, `count` slots open (at most SLOTS_MAX): 1 done, 0 not (256 x 224, or past SLOTS_MAX) */
void video_slot_sets_make(unsigned count);  /* the tile sets for slots 5 to `count` made (video.c) */
static inline unsigned look_slot(uint32_t look) { return look >> 16; }   /* 5 and up, or 0: not in a slot past the original's */
uint32_t slot_look(unsigned slot);          /* slot 1-4: palette_slot_look; 5 and up: loaded, palette bits 7, tile base 0, the slot in the high half */
unsigned look_palette_number(uint32_t look);        /* the look's palette: 8 to 15, or 16 and up for a slot's own (palette 16 + slot - 5) */

#endif
