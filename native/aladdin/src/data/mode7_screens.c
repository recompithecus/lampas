/*
 * mode7_screens.c: the Mode 7 pictures (data.h): per picture the plane's 256 tiles a byte a pixel and its cells, made by
 * the converter.
 */
#include "data/data.h"
#include "data/store.h"

static uint8_t mode7_pixels[MODE7_SCREENS][MODE7_PIXELS];
static uint8_t mode7_cells[MODE7_SCREENS][MODE7_CELLS];

void mode7_screens_store(Store *s)
{
    STORE(s, mode7_pixels);
    STORE(s, mode7_cells);
}

Mode7Picture mode7_picture(Mode7Screen screen)
{
    Mode7Picture p;

    p.pixels = mode7_pixels[(unsigned)screen % MODE7_SCREENS];
    p.cells = mode7_cells[(unsigned)screen % MODE7_SCREENS];
    return p;
}
