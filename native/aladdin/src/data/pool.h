/*
 * pool.h: data/'s byte streams (texts, probe lists, tiles, sound blocks, metatiles), one after
 * another in game.dat's "pool" section. A DataRef to a stream is its place here. Not for the rest of the game.
 */
#ifndef ALADDIN_DATA_POOL_H
#define ALADDIN_DATA_POOL_H

#include <stdint.h>

extern uint8_t *data_pool;
extern uint32_t data_pool_bytes;

const uint8_t *pool_ptr(uint32_t at);
uint8_t pool8(uint32_t at);             /* 0 past the pool */
uint16_t pool16(uint32_t at);

#endif
