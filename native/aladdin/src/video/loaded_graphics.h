/*
 * loaded_graphics.h: the graphics unpacked from the cartridge (unpack.c).
 * Each packed set, each part of a level and each animation set has storage
 * of its own, made once. What the game has loaded, and at what place the
 * cartridge's copy and upload tables name it by, is g.loaded_graphics.
 */
#ifndef ALADDIN_LOADED_GRAPHICS_H
#define ALADDIN_LOADED_GRAPHICS_H

#include <stdint.h>

/* the tables' places run below this; a load that would pass it is not named by them */
#define GRAPHICS_PLACES 0xE000u

/* set `set`'s graphics (UnpackSet) from `offset`; NULL (reported) when `bytes` from there run past them */
const uint8_t *video_set_graphics(uint8_t set, uint32_t offset, uint32_t bytes);

/* what a table of copies or uploads names at `place`: `bytes` of what is loaded there, 0 where nothing was; valid
   until the next call. NULL (reported) when they pass GRAPHICS_PLACES */
const uint8_t *video_graphics_at(uint32_t place, uint32_t bytes);

/* actor kind `kind`'s graphics from `offset` (with none loaded for the kind, the original read from place 0 on);
   NULL when `bytes` from there run past them */
const uint8_t *video_kind_graphics(uint8_t kind, uint32_t offset, uint32_t bytes);

#endif
