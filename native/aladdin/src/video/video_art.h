/*
 * video_art.h: the art the game writes, named by what it is: the tile sets and maps the layers show (video/ makes them),
 * and a place in one of them. data/ gives each upload of the cartridge's tables as its places; video/ writes a place
 * (video_places_put, video.h). Nothing here is an address: the original's video word addresses stay in data/, as the
 * input of the decoder that turns a table's record into its places.
 */
#ifndef ALADDIN_VIDEO_ART_H
#define ALADDIN_VIDEO_ART_H

#include <stdint.h>

/* The maps a layer can show */
typedef enum {
    VIDEO_MAP_BACK,             /* 64 x 32: BG2's (the backdrop's, where a level does not draw it from its whole map) */
    VIDEO_MAP_FRONT,            /* 64 x 32: BG1's (the play field's, the same) */
    VIDEO_MAP_TEXT,             /* 32 x 32: BG3's, the text layer (g.text_map), BG1's on the title */
    VIDEO_MAP_BACK_TALL,        /* 64 x 64: BG2's in levels 7 and $17, the backdrop's picture */
    VIDEO_MAP_KINDS
} VideoMap;

/* The tile sets a layer or the sprites draw from */
typedef enum {
    VIDEO_TILES_LOW,            /* the layers' tiles: 1,024 of 4 bits */
    VIDEO_TILES_HIGH,           /* 1,024 of 4 bits: the sprites' are its tiles 256-767; the title's and the Genie wheel's layers
                                   draw from it too */
    VIDEO_TILES_TEXT,           /* the text layer's: 1,024 of 2 bits */
    VIDEO_TILE_KINDS
} VideoTiles;

/* A place an upload's bytes go to */
typedef enum {
    PLACE_TILES,                /* tiles first.. of a set, planar (32 bytes a 4-bit tile, 16 a 2-bit one) */
    PLACE_MAP,                  /* the cells x.., y.. (w x h) of a map, a word a cell, row by row */
    PLACE_MAP_LOW_BYTES,        /* the same cells' low bytes alone, a byte a cell (level 7's backdrop picture is animated so) */
    PLACE_MAP_HIGH_BYTES        /* their high bytes alone */
} VideoPlaceKind;

typedef struct VideoPlace {
    uint8_t kind;               /* VideoPlaceKind */
    uint8_t object;             /* the VideoTiles or VideoMap */
    uint16_t skip;              /* the upload's bytes before this place's */
    uint16_t first, count;      /* tiles */
    uint8_t x, y, w, h;         /* cells */
} VideoPlace;

/* an upload's places, in its bytes' order (one but for a block that runs from one tile set or map into the next) */
#define VIDEO_PLACES_MAX 4
typedef struct VideoPlaces {
    uint8_t count;
    VideoPlace at[VIDEO_PLACES_MAX];
} VideoPlaces;

#endif
