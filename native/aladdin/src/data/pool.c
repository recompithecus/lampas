#include "data/pool.h"
#include "data/store.h"

uint8_t *data_pool;
uint32_t data_pool_bytes;

void pool_store(Store *s) { store_list(s, &data_pool, 1, &data_pool_bytes); }

const uint8_t *pool_ptr(uint32_t at) { return data_pool + (at < data_pool_bytes ? at : 0); }
uint8_t pool8(uint32_t at) { return at < data_pool_bytes ? data_pool[at] : 0; }
uint16_t pool16(uint32_t at) { return (uint16_t)(pool8(at) | pool8(at + 1) << 8); }
