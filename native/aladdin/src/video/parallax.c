/*
 * parallax.c: the backdrop's scroll, from the play field's.
 *
 * Each frame the scroll update ends in the handler the level picks
 * (g.layer_setup_mode, the original's $083F) that sets the backdrop layer's
 * scroll from the play field's: at the same speed, at half speed, not at
 * all, or in horizontal bands at speeds of their own: the bands make the
 * backdrop's x line by line (g.backdrop_band_x, the per-line effect
 * LINES_BACKDROP_BANDS), BandTable's from the band set's edges in the level
 * each frame, ParallaxDrift's from level 6's band heights and the bands'
 * drifting positions (g.band_position, g.band_speed).
 */
#include <stdio.h>

#include "data/level_tables.h"
#include "data/parallax_tables.h"
#include "system/state.h"
#include "video/parallax.h"
#include "video/video_internal.h"
#include "video/view.h"

#define DRIFT_STEP 0x00C0       /* added to g.band_drift each frame (24 bits, from its fraction byte) */
#define STAGE1_X 0x0F10         /* PlayField3Stages: the player's x where stage 0 can end */
#define STAGE1_SCROLL 0x0F80    /* and the scroll x past which it ends at once */
#define WIDE_X 0x1000           /* past this scroll x the backdrop moves at half speed */
#define BAND_SCROLLS_MAX 16     /* the bands' scrolls a set can have (the original's room for them, $7E:F600-$F61F) */

/* a 16.8 position's whole pixels (the original's word from its second
   byte), and those pixels set, its fraction byte kept */
static uint16_t pixels(uint32_t position)
{
    return (uint16_t)(position >> 8);
}

static void pixels_set(uint32_t *position, uint16_t v)
{
    *position = (*position & 0xFF0000FFu) | (uint32_t)v << 8;
}

#define PLAY (&g.layers[0])
#define BACK (&g.layers[1])

/*
 * @routine 81:C7A5 ParallaxNone
 * WHAT IT DOES: Leaves the backdrop where it is: for levels whose backdrop
 * does not scroll with the play field.
 */
static void parallax_none(void)
{
}

/*
 * @routine 81:C797 ParallaxHalf
 * WHAT IT DOES: Scrolls the backdrop at half the play field's speed, both
 * ways: its pixels the play field's halved.
 */
static void parallax_half(void)
{
    pixels_set(&BACK->scroll_x, (uint16_t)(pixels(PLAY->scroll_x) >> 1));
    pixels_set(&BACK->scroll_y, (uint16_t)(pixels(PLAY->scroll_y) >> 1));
}

/*
 * @routine 81:C7A6 ParallaxFull
 * WHAT IT DOES: Scrolls the backdrop with the play field, at its speed.
 */
static void parallax_full(void)
{
    pixels_set(&BACK->scroll_x, pixels(PLAY->scroll_x));
    pixels_set(&BACK->scroll_y, pixels(PLAY->scroll_y));
}

/*
 * @routine 81:C7B3 ParallaxHalfY
 * WHAT IT DOES: Scrolls the backdrop with the play field across and at half
 * its speed up and down.
 */
static void parallax_half_y(void)
{
    pixels_set(&BACK->scroll_x, pixels(PLAY->scroll_x));
    pixels_set(&BACK->scroll_y, (uint16_t)(pixels(PLAY->scroll_y) >> 1));
}

/*
 * @routine 81:C7C1 ParallaxHalfXY80
 * WHAT IT DOES: Scrolls the backdrop at half the play field's speed both
 * ways, $80 lower.
 */
static void parallax_half_xy80(void)
{
    pixels_set(&BACK->scroll_x, (uint16_t)(pixels(PLAY->scroll_x) >> 1));
    pixels_set(&BACK->scroll_y, (uint16_t)((pixels(PLAY->scroll_y) >> 1) + 0x80));
}

/*
 * @routine 81:C7D4 ParallaxHalfX
 * WHAT IT DOES: Scrolls the backdrop at half the play field's speed across
 * and at its full speed up and down.
 */
static void parallax_half_x(void)
{
    pixels_set(&BACK->scroll_x, (uint16_t)(pixels(PLAY->scroll_x) >> 1));
    pixels_set(&BACK->scroll_y, pixels(PLAY->scroll_y));
}

/* level 6's drifting bands' lines: each band's height (its table, $80:B991, to a band of no lines) at its position's
   pixels, the last band's held to the screen's bottom */
static void drift_lines(void)
{
    unsigned n = level6_band_count(), line = 0;
    uint16_t x = 0;

    for (unsigned band = 0; band < n && line < PICTURE_LINES; band++) {
        unsigned lines = level6_band_lines(band);

        if (!lines)
            break;
        if (band >= DRIFT_BANDS || lines >= 0x80) {
            static int told;

            if (!told++)
                fprintf(stderr, "video: level 6's band %u is not one of the drifting bands\n", band);
            break;
        }
        x = pixels(g.band_position[band]);
        for (; lines && line < PICTURE_LINES; lines--, line++)
            g.backdrop_band_x[line] = x;
    }
    for (; line < PICTURE_LINES; line++)
        g.backdrop_band_x[line] = x;
}

/* level 6's set-up: its drifting bands' lines made, at their positions (0 at the level's start) */
void parallax_drift_bands_set(void)
{
    drift_lines();
    line_effect_made(LINES_BACKDROP_BANDS, level6_band_count() && level6_band_lines(0));
}

/*
 * @routine 81:C7E7 ParallaxDrift
 * WHAT IT DOES: Scrolls a backdrop of 11 horizontal bands, each drifting at
 * its own speed, the tenth fixed to the play field: each band's position
 * (16.8 from its fraction byte, a byte past) steps by its speed; the
 * tenth's pixels become the play field's scroll x; each band's pixels its
 * lines' x (drift_lines), and the first band's BG2's x.
 * HOW: The original adds the speed to the position's low word and the
 * carry into its high word: the 32 bits plus the speed.
 */
static void parallax_drift(void)
{
    for (unsigned i = 0; i < DRIFT_BANDS; i++)
        g.band_position[i] += g.band_speed[i];
    pixels_set(&g.band_position[9], pixels(PLAY->scroll_x));
    drift_lines();
    pixels_set(&g.bg_x[1], pixels(g.band_position[0]));
}

/* BAND_DRIFT stepped on: 24 bits from its fraction byte (the original adds
   two words, so its fourth byte takes the carry) */
static void drift_on(void)
{
    g.band_drift += DRIFT_STEP;
}

static uint16_t drift_pixels(void)
{
    return (uint16_t)(g.band_drift >> 8);
}

/*
 * @routine 81:C948 BandScrolls
 * WHAT IT DOES: Works out each backdrop band's scroll x for this frame, by
 * the band set: set 0 halves the scroll once more per band upward, with two
 * drifting bands of cloud on top; set 2 has four drifting bands that the
 * play field's moves right hold back, over two at half and three quarters
 * of its speed. Both step the drift on first (set 0 after its halving).
 * HOW: Set 0: the scrolls from the bottom band up, the scroll x shifted
 * right once more each; the top two the drift's pixels plus the scroll x,
 * shifted right once and twice. Set 2: the drift's pixels less the scroll
 * x's move right this frame (none if it moved left), plus the scroll x,
 * shifted right 0-3 times for the top four; then the scroll x halved, and
 * plus its quarter. Other sets: the original's jump table has none (its
 * third word is not code), reported.
 */
static void band_scrolls(uint16_t set, uint16_t count, uint16_t scrolls[BAND_SCROLLS_MAX])
{
    uint16_t sx = pixels(PLAY->scroll_x), v, moved;

    if (set == 0) {
        v = sx;
        for (unsigned y = count; y != 0; y--) {
            v = (uint16_t)(v >> 1);
            if (y - 1 < BAND_SCROLLS_MAX)
                scrolls[y - 1] = v;
        }
        drift_on();
        v = (uint16_t)((uint16_t)(drift_pixels() + sx) >> 1);
        scrolls[0] = v;
        scrolls[1] = (uint16_t)(v >> 1);
    } else if (set == 2) {
        drift_on();
        moved = (uint16_t)(sx - g.scroll_x_before);
        if (moved & 0x8000)
            moved = 0;
        g.band_drift = (g.band_drift & 0xFF0000FFu) | (uint32_t)(uint16_t)(drift_pixels() - moved) << 8;
        v = (uint16_t)(drift_pixels() + sx);
        scrolls[0] = v;
        scrolls[1] = (uint16_t)(v >> 1);
        scrolls[2] = (uint16_t)(v >> 2);
        scrolls[3] = (uint16_t)(v >> 3);
        scrolls[4] = (uint16_t)(sx >> 1);
        scrolls[5] = (uint16_t)(sx + (sx >> 2));
    } else {
        fprintf(stderr, "video: band set %u has no scrolls in the original's table\n", set);
    }
}

/*
 * @routine 81:C848 BandTable
 * WHAT IT DOES: Scrolls a backdrop of horizontal bands, each at its own
 * speed: makes the backdrop's x line by line for this frame.
 * HOW: The backdrop's y the play field's; the level's line the bands are
 * looked up from the scroll y + 8, the count the set's bands; BandScrolls.
 * The screen's first line (the original's table's head) at the top band's
 * scroll, which BG2's x takes too; then for each band the screen's line
 * reaches (its edges in the level), its lines (to its lower edge, at most
 * the 224 left) at its scroll; the last band's held to the screen's
 * bottom. The backdrop's x is the play field's halved. (The original wrote
 * a table of runs, in turn in one of two buffers, for channel 4.)
 * @unreachable 81:C8B6-C8B8 The "none: one" step: the band's lines are at
 * least 1 there (the record's proof, master 2026-11-19).
 */
static void band_table(uint16_t set)
{
    uint16_t scrolls[BAND_SCROLLS_MAX] = { 0 };
    uint16_t line_at, count, edge, left = PICTURE_LINES, n, x = 0;
    unsigned band = 0, line = 1;        /* line 0 is the head's */

    pixels_set(&BACK->scroll_y, pixels(PLAY->scroll_y));
    line_at = (uint16_t)(pixels(PLAY->scroll_y) + 8);
    count = (uint16_t)(band_set_count2(set) >> 1);
    band_scrolls(set, count, scrolls);
    edge = band_edge_word(set);
    for (;;) {
        if (line_at >= band_edge_word(edge) && line_at < band_edge_word((uint16_t)(edge + 2))) {
            n = (uint16_t)(band_edge_word((uint16_t)(edge + 2)) - line_at);
            if (n >= left)
                n = left;
            x = band < BAND_SCROLLS_MAX ? scrolls[band] : 0;
            if (line == 1)
                g.backdrop_band_x[0] = x;   /* the head: the first band's scroll */
            for (unsigned k = 0; k < n && line < PICTURE_LINES; k++, line++)
                g.backdrop_band_x[line] = x;
            line_at = band_edge_word((uint16_t)(edge + 2));
            if (left <= n)
                break;                  /* the screen is full */
            left = (uint16_t)(left - n);
        }
        edge = (uint16_t)(edge + 2);
        band++;
        if (--count == 0)
            break;
    }
    if (line == 1) {
        static int told;

        /* no band holds the screen's top line: the scroll y past $7FF6, which no level reaches; the original's table
           would hold one line from its buffer's last use */
        if (!told++)
            fprintf(stderr, "video: the backdrop's bands miss the screen's top line (%04X)\n", line_at);
        x = g.backdrop_band_x[0];
    }
    for (; line < PICTURE_LINES; line++)
        g.backdrop_band_x[line] = x;
    line_effect_made(LINES_BACKDROP_BANDS, 1);
    pixels_set(&g.bg_x[1], g.backdrop_band_x[0]);
    pixels_set(&BACK->scroll_x, (uint16_t)(pixels(PLAY->scroll_x) >> 1));
}

/*
 * @routine 81:CA55 BackdropWideX
 * WHAT IT DOES: PlayField3Stages's x for the backdrop in its later stages:
 * the play field's scroll x up to $1000, past it half as fast.
 */
static void backdrop_wide_x(void)
{
    uint16_t sx = pixels(PLAY->scroll_x);

    pixels_set(&BACK->scroll_x, sx >= WIDE_X ? (uint16_t)(((uint16_t)(sx - WIDE_X) >> 1) + WIDE_X) : sx);
}

/*
 * @routine 81:C9F2 PlayField3Stages
 * WHAT IT DOES: The backdrop of a level that changes as the player goes:
 * stage 0 follows the play field with an offset down until the player
 * reaches x $0F10 on firm ground, or the scroll passes $0F80; stage 1 eases
 * the backdrop's y back to 0, at most 8 a frame, and scrolls it across as
 * stage 2; stage 2 scrolls it across with the play field, at half speed
 * past $1000. Other stages: the original's table has three (reported).
 * HOW: Stage 1's step: the y less itself held to -8..8 (the original
 * adds the negated, held value to the whole word).
 */
static void playfield_3_stages(void)
{
    uint16_t v, d;

    switch (g.backdrop_stage) {
    case 0:
        BackdropFollowOffsetY();
        if (view_pos(pixels(g.actors[0].x)) < STAGE1_X)
            return;
        if (pixels(PLAY->scroll_x) < STAGE1_SCROLL && !PlayerOnFirmGround())
            return;
        g.backdrop_stage = (uint16_t)(g.backdrop_stage + 2);
        return;
    case 2:
        v = pixels(BACK->scroll_y);
        if (v == 0) {
            g.backdrop_stage = (uint16_t)(g.backdrop_stage + 2);
            return;
        }
        if (!(v & 0x8000))
            d = v < 8 ? v : 8;
        else
            d = v >= 0xFFF8 ? v : 0xFFF8;
        pixels_set(&BACK->scroll_y, (uint16_t)(v - d));
        backdrop_wide_x();
        return;
    case 4:
        backdrop_wide_x();
        return;
    default:
        fprintf(stderr, "video: backdrop stage %u is not one of the three\n", g.backdrop_stage);
        return;
    }
}

/*
 * @routine 81:C772 ParallaxUpdate
 * WHAT IT DOES: Sets the backdrop's scroll from the play field's in the way
 * the level asks: its handler, by g.layer_setup_mode (the original's
 * $083F, times 2): 0 ParallaxHalf, 2 ParallaxFull, 4 ParallaxHalfY, 6
 * ParallaxHalfXY80, 8 ParallaxHalfX, $0A BandTableSet2, $0C ParallaxDrift,
 * $0E BandTable, $10 PlayField3Stages, $12 ParallaxNone, $14
 * BackdropFollowOffsetY (the table at $81:C781, 11 words).
 * HOW: ParallaxUpdateLong (81:C77B), its call for other banks, is this.
 */
void ParallaxUpdate(void)
{
    switch (g.layer_setup_mode) {
    case 0x00: parallax_half(); break;
    case 0x02: parallax_full(); break;
    case 0x04: parallax_half_y(); break;
    case 0x06: parallax_half_xy80(); break;
    case 0x08: parallax_half_x(); break;
    case 0x0A: band_table(2); break;    /* BandTableSet2 (81:C7E2) */
    case 0x0C: parallax_drift(); break;
    case 0x0E: band_table(0); break;    /* BandTable (81:C848) */
    case 0x10: playfield_3_stages(); break;
    case 0x12: parallax_none(); break;
    case 0x14: BackdropFollowOffsetY(); break;
    default: {
        static int told;

        if (!told) {
            told = 1;
            fprintf(stderr, "video: parallax handler %u is not in the original's table\n", g.layer_setup_mode);
        }
        break;
    }
    }
}

/* map/'s, wanted (81:B756 PlayerOnFirmGround): a weak placeholder until it lands */
__attribute__((weak)) int PlayerOnFirmGround(void)
{
    static int told;

    if (!told) {
        told = 1;
        fprintf(stderr, "unconverted: PlayerOnFirmGround (map/, wanted by PlayField3Stages)\n");
    }
    return 0;
}
