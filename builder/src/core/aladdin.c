/* aladdin.c: the game's data, game.dat, from the player's ROM: the tables and
 * streams the game loads at start-up (native/aladdin/src/data/data.c), made by
 * the game's own converter (native/aladdin/tools/convert), exactly as
 * native/aladdin/tools/extract_assets.py makes it.
 *
 * The converter reads an image holding each range of the ROM the game's data
 * is in and 0 everywhere else (where the original's code was): the ranges are
 * the game's own list (native/aladdin/tools/assets.csv), written into the
 * builder's build as cart_table.h by builder/build.sh, so they, the converter
 * and the payload's game always agree. */
#include <stdlib.h>
#include <string.h>
#include "rb_int.h"
#include "cart_table.h"
#include "convert.h"

uint8_t *rb_game_data(const uint8_t *rom, size_t *n, char *err, size_t errlen)
{
    uint8_t *img = calloc(1, RB_ROM_SIZE);
    uint8_t *data;
    int i;

    if (!img) {
        rb_err(err, errlen, "out of memory");
        return NULL;
    }
    for (i = 0; i < ALADDIN_CART_RANGES; i++) {
        uint32_t start = k_aladdin_cart[i][0], end = k_aladdin_cart[i][1];

        if (start > end || end > RB_ROM_SIZE) {
            free(img);
            rb_err(err, errlen, "the builder's data table does not fit the ROM");
            return NULL;
        }
        memcpy(img + start, rom + start, end - start);
    }
    data = aladdin_convert(img, n);
    free(img);
    if (!data)
        rb_err(err, errlen, "the game's data could not be made from the ROM");
    return data;
}
