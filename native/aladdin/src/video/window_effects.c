/*
 * window_effects.c: the window effects some screens run as a task: a
 * per-line effect (state.h's LineEffect) set up in a free place (4-7), its
 * lines made from a table set of the cartridge's, and for some changed each
 * frame (the waves, the boxes, the spot, the narrowing window).
 *
 * Converted so far: the task, the place search and start, effects 2, 3
 * and 6 (with the waves), 4, 7, 8, 9, 10, 11 and 12. Effects 0, 1 and 5 are
 * dead (video/NOTES).
 */
#include <stdio.h>
#include <string.h>

#include "data/data.h"
#include "data/video_tables.h"
#include "system/state.h"
#include "system/task.h"
#include "video/video.h"
#include "video/video_internal.h"
#include "video/video_tasks.h"

/* The waves' rows past the first. The original meant a sine for them too, but its index ran into bytes of the
   graphics area that are 0 on the title: their wave is 0, as the original's pictures show. */
#define WAVES_LATER_ROWS 0

/*
 * @routine 82:871B HdmaChannelFree
 * WHAT IT DOES: The highest place of 4-7 whose effect is not shown, or 0
 * when all four are.
 */
static int place_free(void)
{
    for (int place = 7; place >= LINES_PLACE_WINDOWS; place--)
        if (!(g.line_effects_on & LINES_ON(place)))
            return place;
    return 0;
}

/*
 * @routine 82:873B HdmaStart
 * WHAT IT DOES: Sets effect `effect` up in a free place (not shown yet):
 * returns the place, or 0 when none is free. Its lines are made from then
 * on (the effect fills them in as it starts).
 * HOW: The original copied a table set of the cartridge's ($80:BCBB) to its
 * per-line tables and pointed the free channel at it; here each effect
 * decodes the set it names (data/video_tables.c) into its own lines.
 */
static int effect_start(LineEffect effect)
{
    int place = place_free();

    if (!place)
        return 0;
    line_effect_set(place, effect);
    line_effect_made(effect, 1);
    return place;
}

/*
 * @routine 82:82AB HalfSineBuild
 * WHAT IT DOES: A half turn of sines as bytes, 64 rising then the same
 * falling, then their complements: entry `at` of the 256.
 * HOW: The original built the 256 bytes at $7F:5600; here each is worked
 * out where the waves read it.
 */
static uint8_t half_sine(uint8_t at)
{
    uint8_t x = at & 0x3F;
    uint8_t v = quarter_sine_step(at & 0x40 ? x ^ 0x3F : x);

    return at & 0x80 ? (uint8_t)~v : v;
}

/*
 * @routine 82:8226 WindowColoursWait
 * WHAT IT DOES: Sets the windows and colour maths the waves use (BG1 and BG2
 * masked by the windows on the main screen; the colour window window 1, on
 * and inverted; colour maths kept out of it; the fixed colour, red 6, green
 * 3, blue 22, added to the backdrop), then waits a frame.
 */
static TaskRun colours_wait(Task *t)
{
    g.window_main = 0x03;
    g.window_sub = 0x00;
    g.window_use[4] = 0x0;              /* the original's $30: the sprites' nibble 0, the colour's 3 */
    g.window_use[5] = 0x3;
    g.blend_clip = 0;                   /* the original's $20: prevent 2 (inside the colour window) */
    g.blend_prevent = 2;
    g.blend_use_sub = 0;
    g.blend_direct_colour = 0;
    g.blend_subtract = 0;               /* the original's $20: add, on the backdrop */
    g.blend_half = 0;
    g.blend_layers = 0x20;
    g.fixed_red = 0x06;
    g.fixed_green = 0x03;
    g.fixed_blue = 0x16;
    return task_wait(t, 1);
}

/*
 * @routine 82:812C WindowWavesLoop
 * WHAT IT DOES: The waves the wave effects end in, for good: each frame the
 * window's rows are the shape's edges moved by a sine, the sine starting a
 * step on each frame; from the bottom row up, a row more each frame until
 * the rows below $30 are reached, then all of them.
 * HOW: The rows from the shape's last pair up to its second; the first
 * reads the sine at the phase; the others have WAVES_LATER_ROWS (see
 * there), the index a step down for each row from $30 up.
 */
static TaskRun waves_frame(Task *t)
{
    uint16_t y, x = window_shape_last();

    t->own.waves.count = t->own.waves.step;
    t->own.waves.phase = (uint16_t)((t->own.waves.phase & 0xFF00) | (uint8_t)(t->own.waves.phase + 1));
    y = t->own.waves.phase;
    for (;;) {
        uint8_t wave = y < 0x100 ? half_sine((uint8_t)y) : WAVES_LATER_ROWS;

        lines_window_row_set(&g.waves_window, x / 2u, (uint8_t)(wave + window_shape_byte(x)),
                             (uint8_t)(wave + window_shape_byte((uint16_t)(x + 1))));
        if (x >= 0x60)
            y = (uint16_t)(0xFF00 | (uint8_t)(y - 1));
        x = (uint16_t)(x - 2);
        if (!x)
            break;
        if (--t->own.waves.count)
            continue;
        t->own.waves.step++;
        if (x < 0x60)
            t->own.waves.step = 0xFF;
        break;
    }
    return colours_wait(t);
}

/* WindowWavesLoop's start: the phase 0 and the step 1, then the first frame's colours and wait (the original moved
   the window's table to $7F:5300 to build it there) */
static TaskRun waves_start(Task *t, uint16_t *at)
{
    t->own.waves.phase = 0;
    t->own.waves.step = 1;
    *at = 20;
    return colours_wait(t);
}

/*
 * @routine 82:8253 WindowLinesFromShape
 * WHAT IT DOES: Writes the window's left and right edges for up to `lines`
 * rows, from row `edge_row` up: the shape ($82:BBAE) narrowed to at most
 * `half` pixels either side of each row's middle.
 * HOW: From the shape's last pair, back a pair a row: the middle of the
 * shape's left and right; the left edge the larger of the shape's left and
 * the middle less `half`, the right the smaller of its right and the middle
 * plus `half` (each sum a byte, as the original's). Ends past row 0, at the
 * shape's first pair or when the lines run out. (The original adds a shift
 * to each edge, 0 from every caller.)
 */
static void lines_from_shape(uint16_t edge_row, uint8_t lines, uint8_t half)
{
    uint16_t y = window_shape_last();
    int32_t row = edge_row;

    for (;;) {
        uint8_t left = window_shape_byte(y), right = window_shape_byte((uint16_t)(y + 1));
        uint8_t mid = (uint8_t)((uint8_t)(right - left) / 2 + left);
        uint8_t l = (uint8_t)(mid - half), r = (uint8_t)(mid + half);

        if (l < left)
            l = left;
        if (r >= right)
            r = right;
        lines_window_row_set(&g.waves_window, (unsigned)row, l, r);
        if (--row < 0)
            break;
        y = (uint16_t)(y - 2);
        if (!y)
            break;
        if (!--lines)
            break;
    }
}

/* window effect 6's states (WindowEffectTask's resume points) */
enum { OPENING_STEP = 30, OPENING_PAST_NEXT };

#define OPENING_EDGES_ROW 0x80      /* the row the opening works up from */

/* effect 6, then past the shape: a row a frame, the half-height up by one
   (to $80) and halved, until the edges reach the shape's last row */
static TaskRun opening_past(Task *t, uint16_t *at)
{
    uint8_t half = (uint8_t)(t->own.opening.half + 1);

    if (half >= 0x80)
        half = 0x80;
    t->own.opening.half = half;
    lines_from_shape(t->own.opening.edge_row, t->own.opening.lines, (uint8_t)(half >> 1));
    *at = OPENING_PAST_NEXT;
    return colours_wait(t);
}

/* effect 6, opening from the middle: 3 more lines a frame while under $80 */
static TaskRun opening_step(Task *t, uint16_t *at)
{
    t->own.opening.lines = (uint8_t)(t->own.opening.lines + 3);
    if (t->own.opening.lines >= 0x80) {
        t->own.opening.edge_row = OPENING_EDGES_ROW;
        return opening_past(t, at);
    }
    lines_from_shape(OPENING_EDGES_ROW, t->own.opening.lines, t->own.opening.half);
    *at = OPENING_STEP;
    return colours_wait(t);
}

/*
 * @routine 82:819A HdmaEffect6
 * WHAT IT DOES: Window effect 6: a window that opens from the middle of the
 * screen (3 lines a frame), then grows past the shape line by line, then
 * the waves (WindowWavesLoop) for good.
 * HOW: The waves' window (table set $0A, rows from the original's $7E:F800)
 * in a free place; window 1's edges 0; every row no window ($FF, 0); the
 * effect shown; lines 0, the half-height 4; then opening_step each frame,
 * opening_past, the waves.
 */
static TaskRun effect_6(Task *t, uint16_t *at)
{
    int place;

    if (!(place = effect_start(LINES_WAVES_WINDOW)))
        return task_wait(t, 1);
    g.window_edges[0] = 0;
    g.window_edges[1] = 0;
    memset(g.waves_window.left, 0xFF, sizeof g.waves_window.left);
    memset(g.waves_window.right, 0x00, sizeof g.waves_window.right);
    line_effect_show(place);
    t->own.opening.lines = 0;
    t->own.opening.half = 4;
    return opening_step(t, at);
}

/*
 * @routine 82:870D HdmaTableFill
 * WHAT IT DOES: The circle's window (window effect 2's) on its first `rows`
 * rows set to `left` to `right` (the Genie screen's).
 */
void CircleRowsFill(unsigned rows, uint8_t left, uint8_t right)
{
    for (unsigned row = 0; row < rows; row++)
        lines_window_row_set(&g.circle_window, row, left, right);
}

/* the play field's scroll, whole pixels */
static uint16_t view_x(void) { return (uint16_t)(g.layers[0].scroll_x >> 8); }
static uint16_t view_y(void) { return (uint16_t)(g.layers[0].scroll_y >> 8); }

/* `lines` more lines of a window (from line *line), with edges `left` and `right` */
static void window_lines_add(LinesWindow *w, unsigned *line, unsigned lines, uint8_t left, uint8_t right)
{
    for (; lines && *line < PICTURE_LINES; lines--, (*line)++) {
        w->left[*line] = left;
        w->right[*line] = right;
    }
}

#define NO_WINDOW_LEFT 0xFF         /* a line's edges for no window: the left past the right */
#define NO_WINDOW_RIGHT 0x00

/*
 * @routine 82:8417 WindowBoxAt
 * WHAT IT DOES: Adds to the boxes' window, from line *line, the lines of a
 * window 128 pixels wide and up to 96 lines tall whose top left is the
 * level point x, y; returns 0 (the original's C set, nothing added) when
 * the box is off the screen.
 * HOW: The point less the play field's scroll (across, down) is off when
 * across is outside -128 to 255 or down outside -96 to 223. Lines of no
 * window for the lines above the box (down above 0); then the box's lines
 * (96, fewer at the screen's bottom, or down + 97 when it starts above the
 * screen) with the window from across to across + 128, clipped to 0 and
 * 255. (82:8415 WindowBoxOff, the original's way off, is this return.)
 */
static int box_at(unsigned *line, uint16_t x, uint16_t y)
{
    uint16_t across = (uint16_t)(x - view_x()), down = (uint16_t)(y - view_y()), lines;
    uint8_t left, right;

    if (!(across < 0x0100 || (uint16_t)(across + 0x0080) < 0x0100))
        return 0;
    if (!(down < 0x00E0 || (uint16_t)(down + 0x0060) < 0x00E0))
        return 0;
    if ((down & 0x8000) || !down) {
        lines = (uint16_t)(down + 0x0061);
    } else {
        window_lines_add(&g.boxes_window, line, down, NO_WINDOW_LEFT, NO_WINDOW_RIGHT);
        lines = (uint16_t)(0x00E0 - down);
        if (lines >= 0x0060)
            lines = 0x0060;
    }
    if (across & 0x8000) {
        left = 0x00;
        right = (uint8_t)(across + 0x0080);
    } else if ((uint16_t)(0x0100 - across) >= 0x0081) {
        left = (uint8_t)across;
        right = (uint8_t)(across + 0x80);
    } else {
        left = (uint8_t)across;
        right = 0xFF;
    }
    window_lines_add(&g.boxes_window, line, (uint8_t)lines, left, right);
    return 1;
}

/* the resume points of effects 8-11 (WindowEffectTask's) */
enum { BOX_FRAME = 40, LOWER_FRAME, SPOT_FRAME, SPOT_CLOSE, NARROW_FRAME };

/* window effect 8's boxes' places in the level (the two spots it windows) */
#define BOX1_X 0x0E40
#define BOX1_Y 0x00F8
#define BOX2_X 0x0D60
#define BOX2_Y 0x01D8

/* effect 8: each frame the boxes' lines one after the other (the second's below the first's), then no window; and
   window 1's frame edges the first line's (as both boxes can be on the screen only with the first above its top,
   their lines never run past the original's 16-byte table) */
static TaskRun box_frame(Task *t, uint16_t *at)
{
    unsigned line = 0;

    (void)box_at(&line, BOX1_X, BOX1_Y);
    (void)box_at(&line, BOX2_X, BOX2_Y);
    window_lines_add(&g.boxes_window, &line, PICTURE_LINES, NO_WINDOW_LEFT, NO_WINDOW_RIGHT);
    g.window_edges[0] = g.boxes_window.left[0];
    g.window_edges[1] = g.boxes_window.right[0];
    *at = BOX_FRAME;
    return task_wait(t, 1);
}

/* effect 9: the sprites on the sub screen above the line $0200 of the level, kept each frame */
#define LOWER_WINDOW_LINE 0x0200

static void lower_sprites_set(unsigned lines)
{
    for (unsigned i = 0; i < PICTURE_LINES; i++)
        g.lower_sprites[i] = i < lines;
}

static TaskRun lower_frame(Task *t, uint16_t *at)
{
    uint16_t lines = (uint16_t)(LOWER_WINDOW_LINE - view_y());

    if (LOWER_WINDOW_LINE >= view_y()) {
        if (lines >= 0x00F0)
            lines = 0x00F0;
        lines >>= 1;
        if (lines) {
            lower_sprites_set(2u * lines);  /* its table's two runs of `lines` */
            *at = LOWER_FRAME;
            return task_wait(t, 1);
        }
    }
    lower_sprites_set(0);
    *at = LOWER_FRAME;
    return task_wait(t, 1);
}

/* effect 11: a window narrowing over the lines above $00F8 of the level: `top` lines of no window, the window
   (left, ~left) on twice `middle`, then none; each frame a line more above it, its edges a step in, a pair of lines
   fewer. (At the end scene's camera ($B8) middle starts at $70, so neither count reaches the original's $80, a
   table's run of a value each line.) */
static void narrow_lines(const Task *t)
{
    unsigned line = 0;

    window_lines_add(&g.narrow_window, &line, t->own.narrow.top, NO_WINDOW_LEFT, NO_WINDOW_RIGHT);
    window_lines_add(&g.narrow_window, &line, 2u * t->own.narrow.middle, t->own.narrow.left,
                     (uint8_t)~t->own.narrow.left);
    window_lines_add(&g.narrow_window, &line, PICTURE_LINES, NO_WINDOW_LEFT, NO_WINDOW_RIGHT);
}

static TaskRun narrow_frame(Task *t, uint16_t *at)
{
    t->own.narrow.top++;
    t->own.narrow.left++;
    t->own.narrow.middle--;
    narrow_lines(t);
    if (!t->own.narrow.middle)
        return task_exit(t);
    *at = NARROW_FRAME;
    return task_wait(t, 1);
}

/* effect 10: window and colour maths round a spot of the level */
#define SPOT_X 0x0E78
#define SPOT_Y 0x0144

/* its window: twice `lines` lines from across to right, then none; no lines at all when `lines` is 0 */
static void spot_lines(unsigned lines, uint8_t across, uint8_t right)
{
    unsigned line = 0;

    window_lines_add(&g.spot_window, &line, 2u * lines, across, right);
    window_lines_add(&g.spot_window, &line, PICTURE_LINES, NO_WINDOW_LEFT, NO_WINDOW_RIGHT);
    line_effect_made(LINES_SPOT_WINDOW, lines != 0);
}

/* the colour maths and fixed colour effect 10 leaves off */
static void spot_colours_off(void)
{
    g.fixed_red = 0;
    g.fixed_green = 0;
    g.fixed_blue = 0;
    g.blend_prevent = 0;
    g.blend_clip = 0;
    g.blend_use_sub = 1;                /* the sub screen, not the fixed colour */
    g.blend_direct_colour = 0;
    g.blend_layers = 0x13;              /* layers 1, 2 and sprites, halved */
    g.blend_half = 1;
    g.blend_subtract = 0;
}

/* effect 10, closing: the window's edges a step in each frame until they cross; then the colour maths off
   and its place hidden, and the task ends */
static TaskRun spot_closing(Task *t, uint16_t *at)
{
    *at = SPOT_CLOSE;
    return task_wait(t, 1);
}

static TaskRun spot_closed_step(Task *t, uint16_t *at)
{
    g.window_edges[2]++;
    g.window_edges[3]--;
    if (g.line_effects_made >> LINES_SPOT_WINDOW & 1)
        spot_lines(t->own.spot.lines, g.window_edges[2], g.window_edges[3]);
    if (g.window_edges[3] >= g.window_edges[2])
        return spot_closing(t, at);
    spot_colours_off();
    line_effect_hide(t->own.spot.place);
    return task_exit(t);
}

static TaskRun spot_frame(Task *t, uint16_t *at)
{
    uint16_t down = (uint16_t)(SPOT_Y - view_y() - g.layer_offset_y);

    if (down < 0x00E0) {
        uint16_t across = (uint16_t)(SPOT_X - view_x() - g.bg1_x_shift);

        if (across < 0x0100) {
            unsigned right = (uint8_t)across + 0x10u;

            if (right > 0xFF)
                right = 0xFF;
            g.window_edges[3] = (uint8_t)right;
            g.window_edges[2] = (uint8_t)across;
            t->own.spot.lines = (uint8_t)((down >> 1) + (down & 1));
            spot_lines(t->own.spot.lines, (uint8_t)across, (uint8_t)right);
            g.fixed_red = 0x08;
            g.fixed_green = 0x08;
            g.fixed_blue = 0x10;
            g.blend_prevent = 2;                /* the colour maths kept out of the colour window's inside */
            g.blend_clip = 0;
            g.blend_use_sub = 0;
            g.blend_direct_colour = 0;
            g.blend_layers = 0x33;              /* layers 1, 2, sprites and the backdrop, added */
            g.blend_half = 0;
            g.blend_subtract = 0;
            if (g.scene_cue_close)
                return spot_closing(t, at);
            *at = SPOT_FRAME;
            return task_wait(t, 1);
        }
    }
    line_effect_made(LINES_SPOT_WINDOW, 0);     /* off the screen: no lines */
    g.fixed_red = 0;
    g.fixed_green = 0;
    g.fixed_blue = 0;
    g.window_edges[2] = 0x00;
    g.blend_prevent = 0;                        /* the colour maths off as spot_colours_off leaves it */
    g.blend_clip = 0;
    g.blend_use_sub = 1;
    g.blend_layers = 0x13;
    g.blend_half = 1;
    g.blend_subtract = 0;
    *at = SPOT_FRAME;
    return task_wait(t, 1);
}

/* effects 4, 7 and 12: a band of lines that shows one of two values, the rest the other, by the table set */
static void band_second(uint8_t set, uint8_t second[PICTURE_LINES])
{
    window_set_second(set, second);
}

/* effects 4 and 7: the picture's mode in a band (table set `set`): `first` where the set names its first value,
   `second` elsewhere */
static void mode_band_set(uint8_t set, uint8_t first, uint8_t second)
{
    uint8_t which[PICTURE_LINES], mode[PICTURE_LINES];

    band_second(set, which);
    for (int i = 0; i < PICTURE_LINES; i++)
        mode[i] = which[i] ? second : first;
    lines_mode_make(&g.mode_band, mode);
}

/*
 * @routine 82:8000 WindowEffectTask
 * WHAT IT DOES: Runs window effect `param` / 2, retrying each frame while
 * no place is free.
 * HOW: The effects, by the task's parameter:
 *   effect 2 (82:80E2): the circle's window (table set 4: its rows, from
 *     the original's $7E:F500) shown; ends.
 *   effect 3 (82:80F6): the waves' window (set $0A); the shape's pairs from
 *     the last down to the second its rows; shown; the waves for good.
 *   effect 6 (82:819A): effect_6.
 *   effects 8, 9, 10, 11 (82:8388, 82:867B, 82:84CB, 82:860B): window boxes, the
 *     sprites below $0200 off the sub screen, the spot window with colour maths, the narrowing window.
 *   effect 4 (82:82DB): set 6: the mode 7 where it names its first value,
 *     0 elsewhere; shown; a 2-frame wait for good.
 *   effect 7 (82:8307): set $0C: mode 1 where it names its first value, 7
 *     elsewhere; shown; a 2-frame wait for good.
 *   effect 12 (82:86CF): set $14: the main screen's layers where it names
 *     its first value, their BG layers elsewhere; shown; the sprites masked
 *     by window 1 on both screens (inverted), window 1 from $38 to $C7, the
 *     BG layers' window use 0; ends.
 */
TaskRun WindowEffectTask(Task *t)
{
    uint16_t *at = task_enter(t);
    int place;

    switch (*at) {
    case 20:                            /* the waves, each frame */
        return waves_frame(t);
    case 10:                            /* effect 4: waiting for good */
        return task_wait(t, 2);
    case BOX_FRAME:
        return box_frame(t, at);
    case LOWER_FRAME:
        return lower_frame(t, at);
    case SPOT_FRAME:
        return spot_frame(t, at);
    case SPOT_CLOSE:
        return spot_closed_step(t, at);
    case NARROW_FRAME:
        return narrow_frame(t, at);
    case OPENING_STEP:
        return opening_step(t, at);
    case OPENING_PAST_NEXT:
        t->own.opening.lines++;
        t->own.opening.edge_row++;
        if (2u * t->own.opening.edge_row < window_shape_last())
            return opening_past(t, at);
        return waves_start(t, at);
    default:
        break;
    }
    switch (t->param) {
    case 0x04:
        if (!(place = effect_start(LINES_CIRCLE_WINDOW)))
            return task_wait(t, 1);
        line_effect_show(place);
        return task_exit(t);
    case 0x06:
        if (!(place = effect_start(LINES_WAVES_WINDOW)))
            return task_wait(t, 1);
        for (uint16_t x = window_shape_last(); x; x = (uint16_t)(x - 2))
            lines_window_row_set(&g.waves_window, x / 2u, window_shape_byte(x), window_shape_byte((uint16_t)(x + 1)));
        line_effect_show(place);
        return waves_start(t, at);
    case 0x0C:
        return effect_6(t, at);
    case 0x10:                          /* effect 8: windows round two places in the level */
        if (!(place = effect_start(LINES_BOXES_WINDOW)))
            return task_wait(t, 1);
        window_set_edges(0x0E, g.boxes_window.left, g.boxes_window.right);
        g.scene_cue_first++;
        line_effect_show(place);
        *at = BOX_FRAME;
        return task_wait(t, 1);
    case 0x12:                          /* effect 9: the sprites off the sub screen below the line $0200 of the level */
        if (!(place = effect_start(LINES_LOWER_SPRITES)))
            return task_wait(t, 1);
        lower_sprites_set(PICTURE_LINES);   /* table set $16 at first: every line */
        line_effect_show(place);
        *at = LOWER_FRAME;
        return task_wait(t, 1);
    case 0x14:                          /* effect 10: window and colour maths round a spot of the level */
        if (!(place = effect_start(LINES_SPOT_WINDOW)))
            return task_wait(t, 1);
        line_effect_show(place);
        t->own.spot.place = (uint8_t)place;
        t->own.spot.lines = 1;          /* table set $10's */
        g.window_main = 0;
        g.window_sub = 0;
        for (int i = 0; i < 4; i++)
            g.window_use[i] = 0;
        g.window_use[4] = 0x0;          /* the original's WOBJSEL $C0: the colour window's window 2, on and inverted */
        g.window_use[5] = 0xC;
        return spot_frame(t, at);
    case 0x16:                          /* effect 11: a window narrowing over the lines above $00F8 of the level */
        if (!(place = effect_start(LINES_NARROW_WINDOW)))
            return task_wait(t, 1);
        line_effect_show(place);
        g.window_edges[2] = 0xFF;
        g.window_edges[3] = 0x00;
        t->own.narrow.top = 1;          /* table set $12's */
        t->own.narrow.left = 0x00;
        t->own.narrow.middle = (uint8_t)((uint8_t)(0x00F8 - view_y()) + 0x30);
        narrow_lines(t);
        *at = NARROW_FRAME;
        return task_wait(t, 1);
    case 0x08:
        if (!(place = effect_start(LINES_MODE_BAND)))
            return task_wait(t, 1);
        mode_band_set(0x06, 7, 0);
        line_effect_show(place);
        *at = 10;
        return task_wait(t, 2);
    case 0x0E:
        if (!(place = effect_start(LINES_MODE_BAND)))
            return task_wait(t, 1);
        mode_band_set(0x0C, 1, 7);
        line_effect_show(place);
        *at = 10;
        return task_wait(t, 2);
    case 0x18: {
        uint8_t which[PICTURE_LINES], layers[PICTURE_LINES];

        if (!(place = effect_start(LINES_SPRITE_BAND)))
            return task_wait(t, 1);
        band_second(0x14, which);
        for (int i = 0; i < PICTURE_LINES; i++)
            layers[i] = which[i] ? (uint8_t)(g.main_layers & 0x0F) : g.main_layers;
        lines_layers_make(&g.sprite_band, layers);
        line_effect_show(place);
        g.window_main = 0x10;
        g.window_sub = 0x10;
        g.window_edges[0] = 0x38;
        g.window_edges[1] = 0xC7;
        for (int i = 0; i < 4; i++)
            g.window_use[i] = 0;        /* the BG layers' nibbles ($03AA, $03AB) */
        g.window_use[4] = 0x3;          /* the original's 3: the sprites' window 1, on and inverted */
        g.window_use[5] = 0x0;
        return task_exit(t);
    }
    default: {
        static int told[16];

        if (!told[t->param / 2 & 15]) {
            told[t->param / 2 & 15] = 1;
            fprintf(stderr, "unconverted: window effect %u (WindowEffectTask)\n", t->param / 2);
        }
        return task_exit(t);
    }
    }
}
