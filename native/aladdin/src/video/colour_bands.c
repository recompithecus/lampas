/*
 * colour_bands.c: the colour band task: the fixed colour set line by line
 * (the per-line effect LINES_COLOUR_BANDS, in place 7), its lower bands
 * pulsing dimmer and back.
 */
#include "data/video_tables.h"
#include "system/state.h"
#include "system/task.h"
#include "video/video_internal.h"
#include "video/video_tasks.h"

#define DIMMED_FROM 17              /* the 18th band on is dimmed (in the cartridge's list that is its end: no line is) */

/*
 * @routine 81:A08A ColourBandsWrite
 * WHAT IT DOES: Makes the colour bands' lines, the bands from the 18th on
 * dimmed by the task's step (not below 0).
 * HOW: The bands from the cartridge's list (data/video_tables.c), each its
 * lines and the colour channels it sets to its level, down the screen until
 * a band of no lines; the lines past the last keep its colour. A channel no
 * band above has set is the frame's (-1). (The original wrote the list to
 * the spare of two buffers and pointed channel 7 at it.)
 */
static void colour_bands_write(Task *t)
{
    LinesColour *c = &g.colour_bands;
    unsigned n = colour_band_count(), line = 0;
    int8_t red = -1, green = -1, blue = -1;

    for (unsigned i = 0; i < n && line < PICTURE_LINES; i++) {
        ColourBand b = colour_band(i);
        uint8_t value = (uint8_t)(b.level | b.sets << 5);

        if (!b.lines)
            break;
        if (i >= DIMMED_FROM) {
            value = (uint8_t)(value - t->own.bands.step);
            if (value & 0x80)
                value = 0;
        }
        if (value & 0x20)
            red = (int8_t)(value & 0x1F);
        if (value & 0x40)
            green = (int8_t)(value & 0x1F);
        if (value & 0x80)
            blue = (int8_t)(value & 0x1F);
        for (unsigned k = 0; k < b.lines && line < PICTURE_LINES; k++, line++) {
            c->red[line] = red;
            c->green[line] = green;
            c->blue[line] = blue;
        }
    }
    for (; line < PICTURE_LINES; line++) {
        c->red[line] = red;
        c->green[line] = green;
        c->blue[line] = blue;
    }
    line_effect_made(LINES_COLOUR_BANDS, n && colour_band(0).lines);     /* no first band: no lines */
}

/*
 * @routine 81:A00C ColourBandTask
 * WHAT IT DOES: A task that shows colour bands down the screen through the
 * fixed colour, its lower bands pulsing for good: dimmed a step every 4
 * frames to 16, held $1F frames, brightened back the same way, held again.
 * HOW: The fixed colour's red 12; colour maths adding to BG2 (the original's
 * 2 and 0); the colour window's window 2 on (its $80); the bands
 * written and shown (place 7), then a frame's wait.
 */
TaskRun ColourBandTask(Task *t)
{
    uint16_t *at = task_enter(t);

    switch (*at) {
    case 0:
        t->own.bands.step = 0;
        g.fixed_red = 0x0C;
        g.blend_subtract = 0;
        g.blend_half = 0;
        g.blend_layers = 0x02;
        g.blend_prevent = 0;
        g.blend_clip = 0;
        g.blend_use_sub = 0;
        g.blend_direct_colour = 0;
        g.window_use[4] = 0x0;
        g.window_use[5] = 0x8;
        line_effect_set(LINES_PLACE_COLOUR_BANDS, LINES_COLOUR_BANDS);
        colour_bands_write(t);
        line_effect_show(LINES_PLACE_COLOUR_BANDS);
        *at = 1;
        return task_wait(t, 1);
    case 1:                             /* dimming */
        t->own.bands.step++;
        colour_bands_write(t);
        *at = t->own.bands.step == 0x10 ? 2 : 1;
        return task_wait(t, 4);
    case 2:                             /* held dim */
        *at = 3;
        return task_wait(t, 0x1F);
    case 3:                             /* brightening */
        t->own.bands.step--;
        colour_bands_write(t);
        *at = t->own.bands.step == 0 ? 4 : 3;
        return task_wait(t, 4);
    case 4:                             /* held bright */
    default:
        *at = 1;
        return task_wait(t, 0x1F);
    }
}
