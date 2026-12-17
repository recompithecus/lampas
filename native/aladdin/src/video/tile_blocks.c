/*
 * tile_blocks.c: 16 x 16 blocks of map words written to a map (the password
 * screen's pictures).
 */
#include "system/state.h"
#include "video/video.h"

/*
 * @routine 81:A287 TileBlockQueue
 * WHAT IT DOES: Writes four 16 x 16 blocks, two by two, to `map` at cell
 * x, y: from a sheet 16 tiles wide, each block t, t + 1 over t + 16, t + 17,
 * t stepping by 2 from block to block (left, right, then the two below).
 * HOW: The original queued the blocks (a video address and four words
 * each, $1B44) for its NMI at the frame's end; they go to the map at once
 * here (held to the update's end with the rest, between.h). TileBlockQueueRun
 * (81:A23C) and TileBlockQueueOne (81:A260), its one-block forms, have no
 * callers.
 */
void TileBlockQueue(VideoMap map, unsigned x, unsigned y, uint16_t t)
{
    uint16_t cells[4 * 4];

    for (unsigned b = 0; b < 4; b++, t = (uint16_t)(t + 2)) {
        unsigned bx = (b & 1) * 2, by = (b >> 1) * 2;

        cells[by * 4 + bx] = t;
        cells[by * 4 + bx + 1] = (uint16_t)(t + 1);
        cells[(by + 1) * 4 + bx] = (uint16_t)(t + 16);
        cells[(by + 1) * 4 + bx + 1] = (uint16_t)(t + 17);
    }
    video_map_put(map, x, y, 4, 4, cells);
}
