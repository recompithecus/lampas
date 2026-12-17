/*
 * lines.c: the per-line effects (state.h's LineEffect). Each place that is
 * shown (g.line_effects_on) holds an effect whose values for each line are
 * kept by the effect itself, as the engine's per-line fields or the game's
 * own places and colours; here they go to the engine (nshvc_lines), place
 * by place in order, so a later place's lines are over an earlier's. Between
 * updates the windows and the scrolls are eased line by line (between.h).
 */
#include <stdio.h>
#include <string.h>

#include "nshvc/nshvc.h"
#include "data/video_tables.h"
#include "system/state.h"
#include "video/between.h"
#include "video/level_maps.h"
#include "video/video_internal.h"
#include "video/view.h"

#define LINES PICTURE_LINES

/*
 * A window's edges in the picture's columns: the original's 256 columns sit at view.dx (the engine's origin moves
 * the layers and the lines, not the windows). A left edge at the screen's left edge (0) and a right edge at its
 * right edge (255) go on to the picture's, so the columns beside the original's screen behave as its edge columns
 * (a window that covers a line to its end covers the frame beside it; an empty one stays empty).
 */
int32_t video_window_left(int32_t left)
{
    return left == 0 ? 0 : left + view.dx;
}

int32_t video_window_right(int32_t right)
{
    return right == VIEW_ORIGINAL_W - 1 ? view.w - 1 : right + view.dx;
}

/* the per-line tables the cartridge holds for the levels (data/video_tables.c), as the engine's fields: made once */

void lines_layers_make(LinesLayers *l, const uint8_t layers[LINES])
{
    for (int i = 0; i < LINES; i++) {
        for (int k = 0; k < 4; k++)
            l->bg[k][i] = layers[i] >> k & 1;
        l->sprites[i] = layers[i] >> 4 & 1;
    }
}

void lines_mode_make(LinesMode *m, const uint8_t mode[LINES])
{
    m->modes = 0;
    m->other_mode = 0xFF;
    for (int i = 0; i < LINES; i++) {
        m->mode[i] = mode[i] & 7;
        m->bg3_priority[i] = mode[i] >> 3 & 1;
        for (int k = 0; k < 4; k++)
            m->tile_size[k][i] = mode[i] >> (4 + k) & 1 ? 16 : 8;
        m->modes |= (uint8_t)(1u << (mode[i] & 7));
        if (m->other_mode == 0xFF && (mode[i] & 7) != 7)
            m->other_mode = (uint8_t)(mode[i] & 7);
    }
}

static const LinesLayers *level_layers(LevelLineTable table)
{
    static LinesLayers made[2];
    static uint8_t have[2];
    int k = table == LEVEL11_LAYERS_LINES;

    if (!have[k]) {
        const uint16_t *v = level_line_values(table);
        uint8_t layers[LINES];

        for (int i = 0; i < LINES; i++)
            layers[i] = (uint8_t)v[i];
        lines_layers_make(&made[k], layers);
        have[k] = 1;
    }
    return &made[k];
}

static const LinesMode *level11_mode(void)
{
    static LinesMode made;
    static int have;

    if (!have) {
        const uint16_t *v = level_line_values(LEVEL11_MODE_LINES);
        uint8_t mode[LINES];

        for (int i = 0; i < LINES; i++)
            mode[i] = (uint8_t)v[i];
        lines_mode_make(&made, mode);
        have = 1;
    }
    return &made;
}

/* ---- what each effect sets ---- */

typedef enum {
    DRIVES_NOTHING, DRIVES_MAIN_LAYERS, DRIVES_SUB_LAYERS, DRIVES_MODE, DRIVES_BG2_X, DRIVES_BG3_Y, DRIVES_WINDOW1,
    DRIVES_WINDOW2, DRIVES_FIXED_COLOUR, DRIVES_BG34_WINDOW_USE
} Drives;

static Drives drives(uint8_t effect)
{
    switch (effect) {
    case LINES_LEVEL6_LAYERS:
    case LINES_LEVEL11_LAYERS:
    case LINES_SPRITE_BAND:
        return DRIVES_MAIN_LAYERS;
    case LINES_LOWER_SPRITES:
        return DRIVES_SUB_LAYERS;
    case LINES_LEVEL11_MODE:
    case LINES_MODE_BAND:
        return DRIVES_MODE;
    case LINES_BACKDROP_BANDS:
        return DRIVES_BG2_X;
    case LINES_LEVEL11_BG3_Y:
        return DRIVES_BG3_Y;
    case LINES_CIRCLE_WINDOW:
    case LINES_WAVES_WINDOW:
    case LINES_BOXES_WINDOW:
        return DRIVES_WINDOW1;
    case LINES_SPOT_WINDOW:
    case LINES_NARROW_WINDOW:
        return DRIVES_WINDOW2;
    case LINES_COLOUR_BANDS:
        return DRIVES_FIXED_COLOUR;
    case LINES_TEXT_BANDS:
        return DRIVES_BG34_WINDOW_USE;
    default:
        return DRIVES_NOTHING;
    }
}

/* Whether a picture eases one effect's lines into another's (in the same place, between two states): the same
   effect, or two that set the same window and that the original read the same way, a line's edges from the game's
   tables through a pointer: the circle's window and the waves' (window 1), the spot's and the narrowing one
   (window 2) */
static int alike(uint8_t a, uint8_t b)
{
    if (a == b)
        return 1;
    if ((a == LINES_CIRCLE_WINDOW || a == LINES_WAVES_WINDOW) && (b == LINES_CIRCLE_WINDOW || b == LINES_WAVES_WINDOW))
        return 1;
    return (a == LINES_SPOT_WINDOW || a == LINES_NARROW_WINDOW) && (b == LINES_SPOT_WINDOW || b == LINES_NARROW_WINDOW);
}

/* whether the effect in `place` is shown in state `s`, and the effect */
static int shown(const GameState *s, int place, uint8_t *effect)
{
    *effect = s->line_effect[place];
    return (s->line_effects_on & LINES_ON(place)) != 0;
}

/* whether an effect gives its lines a value in state `s` (else it sets nothing: g.line_effects_made) */
static int has_lines(const GameState *s, uint8_t effect)
{
    switch (effect) {
    case LINES_NONE: return 0;
    case LINES_LEVEL6_LAYERS:
    case LINES_LEVEL11_MODE:
    case LINES_LEVEL11_BG3_Y:
    case LINES_LEVEL11_LAYERS:
    case LINES_TEXT_BANDS: return 1;
    default: return s->line_effects_made >> effect & 1;
    }
}

static const LinesWindow *window_of(const GameState *s, uint8_t effect)
{
    switch (effect) {
    case LINES_CIRCLE_WINDOW: return &s->circle_window;
    case LINES_WAVES_WINDOW: return &s->waves_window;
    case LINES_BOXES_WINDOW: return &s->boxes_window;
    case LINES_SPOT_WINDOW: return &s->spot_window;
    default: return &s->narrow_window;
    }
}

/* a window's lines in state `s`, each its left edge and its right << 8 (from the effect's first line) */
static void window_values(const GameState *s, uint8_t effect, uint32_t v[LINES])
{
    const LinesWindow *w = window_of(s, effect);

    for (int i = 0; i < LINES; i++)
        v[i] = w->left[i] | (uint32_t)w->right[i] << 8;
}

static const uint16_t *scroll_of(const GameState *s, uint8_t effect)
{
    return effect == LINES_BACKDROP_BANDS ? s->backdrop_band_x : level_line_values(LEVEL11_BG3_Y_LINES);
}

static const LinesMode *mode_of(const GameState *s, uint8_t effect)
{
    return effect == LINES_MODE_BAND ? &s->mode_band : level11_mode();
}

/* ---- the easing between updates ---- */

/* A line's value eased towards the newest update's (between.h): a window's edges a byte each, a scroll 16 bits, each
   the shorter way round and only within 64 (a jump is shown where it was) */
static uint32_t window_ease(uint32_t was, uint32_t now)
{
    uint32_t l = (uint8_t)(was + (uint32_t)between_ease(was & 0xFF, now & 0xFF, 0, 8, 64));
    uint32_t r = (uint8_t)((was >> 8) + (uint32_t)between_ease(was >> 8 & 0xFF, now >> 8 & 0xFF, 0, 8, 64));

    return l | r << 8;
}

static uint16_t scroll_ease(uint16_t was, uint16_t now)
{
    return (uint16_t)(was + (uint32_t)between_ease(was, now, 0, 16, 64));
}

static uint8_t *window_far;         /* the developer's (video_lines_windows_sample): the lines whose step is too far to ease */

/* A window's lines eased with the windows' own steps (between.h): from their step before the newest to the newest,
   when the place has an effect alike in both that sets the same window. 0 (nothing changed) when the windows' states
   do not both have it. Where the newest step came before the easing to the one before had ended, a line eases from
   where the pictures had got to */
static int window_track(int place, uint8_t effect, uint32_t value[LINES], uint32_t lines)
{
    static uint32_t from[LINES], to[LINES], before[LINES];
    const GameState *p, *w, *n;
    float pf, at, keep;
    uint8_t ep, ew, en;

    if (!between_windows(&p, &pf, &w, &n, &at))
        return 0;
    if (!shown(w, place, &ew) || !shown(n, place, &en) || drives(ew) != drives(effect) || drives(en) != drives(effect) ||
        !alike(ew, en))
        return 0;
    if (!has_lines(w, ew) || !has_lines(n, en))
        return 1;
    window_values(w, ew, from);
    window_values(n, en, to);
    if (pf < 1.0f && shown(p, place, &ep) && drives(ep) == drives(effect) && alike(ep, ew) && has_lines(p, ep)) {
        window_values(p, ep, before);
        keep = between_amount_set(pf);
        for (uint32_t i = 0; i < lines; i++)
            from[i] = window_ease(before[i], from[i]);
        between_amount_set(keep);
    }
    keep = between_amount_set(at);
    for (uint32_t i = 0; i < lines; i++) {
        /* at its step's end the newest exactly, a step too far to ease too */
        value[i] = at >= 1.0f ? to[i] : window_ease(from[i], to[i]);
        if (window_far && at < 1.0f) {
            int dl = (int)(to[i] & 0xFF) - (int)(from[i] & 0xFF), dr = (int)(to[i] >> 8 & 0xFF) - (int)(from[i] >> 8 & 0xFF);

            window_far[i] = (uint8_t)(dl > 64 || dl < -64 || dr > 64 || dr < -64);
        }
    }
    between_amount_set(keep);
    return 1;
}

/* the frame's own window edges (g.window_edges) as a picture shows them: eased with the windows' steps */
void video_window_edges(uint8_t e[4])
{
    const GameState *p, *w, *n;
    float pf, at, keep;
    uint8_t from[4];

    if (!between_windows(&p, &pf, &w, &n, &at)) {
        memcpy(e, g.window_edges, 4);
        return;
    }
    keep = between_amount_set(pf);  /* where the pictures had got to when the newest step came */
    for (int k = 0; k < 4; k++)
        from[k] = pf >= 1.0f ? w->window_edges[k]
                             : (uint8_t)(p->window_edges[k] + between_ease(p->window_edges[k], w->window_edges[k], 0, 8, 64));
    between_amount_set(at);
    for (int k = 0; k < 4; k++)     /* at the step's end, the newest exactly */
        e[k] = at >= 1.0f ? n->window_edges[k] : (uint8_t)(from[k] + between_ease(from[k], n->window_edges[k], 0, 8, 64));
    between_amount_set(keep);
}

/* the same place's effect at the newest update, when alike and with lines there: NULL otherwise */
static const GameState *now_alike(int place, uint8_t effect, uint8_t *now_effect)
{
    const GameState *n = between_now();

    if (!shown(n, place, now_effect) || !alike(*now_effect, effect) || !has_lines(n, *now_effect))
        return NULL;
    return n;
}

/* ---- to the engine: each effect's lines from line `top` (the first after the split's), `lines` of them ---- */

static void send_window(int place, uint8_t effect, uint32_t top, uint32_t lines)
{
    static uint32_t value[LINES], now[LINES];
    static int32_t field[LINES];
    int one = drives(effect) == DRIVES_WINDOW1;

    window_values(&g, effect, value);
    if (between_easing() && !window_track(place, effect, value, lines)) {
        uint8_t en;
        const GameState *n = now_alike(place, effect, &en);

        if (n) {
            window_values(n, en, now);
            for (uint32_t i = 0; i < lines; i++)
                value[i] = window_ease(value[i], now[i]);
        }
    }
    /* the original's columns, in the picture's: the engine's origin does not move windows (video_window_left) */
    for (uint32_t i = 0; i < lines; i++)
        field[i] = video_window_left((int32_t)(value[i] & 0xFF));
    nshvc_lines(top, lines, one ? NSHVC_LINE_WIN1_LEFT : NSHVC_LINE_WIN2_LEFT, field);
    for (uint32_t i = 0; i < lines; i++)
        field[i] = video_window_right((int32_t)(value[i] >> 8 & 0xFF));
    nshvc_lines(top, lines, one ? NSHVC_LINE_WIN1_RIGHT : NSHVC_LINE_WIN2_RIGHT, field);
}

static void send_scroll(int place, uint8_t effect, uint32_t top, uint32_t lines)
{
    static uint16_t value[LINES];
    static int32_t field[LINES], sub[LINES];   /* sub: the eased lines' fractions (engine 6.10), 256ths; 0 where not eased */
    int bg2 = drives(effect) == DRIVES_BG2_X;

    memcpy(value, scroll_of(&g, effect), sizeof value);
    memset(sub, 0, sizeof sub);
    if (between_easing()) {
        uint8_t en;
        const GameState *n = now_alike(place, effect, &en);

        if (n) {
            const uint16_t *now = scroll_of(n, en);

            for (uint32_t i = 0; i < lines; i++) {
                if (between_fractions()) {
                    /* a whole scroll at each update, eased in 256ths: its whole pixels and its fraction */
                    int64_t fx = between_ease_fx((int64_t)value[i] << 8, (int64_t)now[i] << 8, 24, 64 << 8);

                    sub[i] = (int32_t)(fx & 0xFF);
                    value[i] = (uint16_t)(fx >> 8);
                } else {
                    value[i] = scroll_ease(value[i], now[i]);
                }
            }
        }
    }
    if (bg2) {
        /* 10 bits as the hardware's scroll; BG2 shown from a level's whole-level map (video/level_maps.c) is longer
           than that, so its scroll is a signed 16-bit position, from the level's (0, 0) inside the map's margins */
        int32_t mx, my;
        int whole = level_maps_active(1);

        level_maps_margin(1, &mx, &my);
        for (uint32_t i = 0; i < lines; i++)
            field[i] = whole ? (int16_t)value[i] + mx : value[i] & 0x3FF;
        if (video_level_view())
            for (uint32_t i = 0; i < lines; i++)
                field[i] -= view.dx;    /* the original's screen is dx across in a level's view (video_draw) */
    } else {
        for (uint32_t i = 0; i < lines; i++)
            field[i] = value[i] & 0x3FF;
    }
    nshvc_lines(top, lines, bg2 ? NSHVC_LINE_SCROLL_X + 1 : NSHVC_LINE_SCROLL_Y + 2, field);
    if (between_fractions())        /* the eased lines' fractions, and 0 on the lines not eased (engine 6.10) */
        nshvc_lines(top, lines, bg2 ? NSHVC_LINE_SCROLL_X_SUB + 1 : NSHVC_LINE_SCROLL_Y_SUB + 2, sub);
}

static void send_layers(const LinesLayers *l, nshvc_line_field first_bg, nshvc_line_field sprites, uint32_t top, uint32_t lines)
{
    for (int k = 0; k < 4; k++)
        nshvc_lines(top, lines, (nshvc_line_field)(first_bg + k), l->bg[k]);
    nshvc_lines(top, lines, sprites, l->sprites);
}

static void send_place(int place, uint32_t top)
{
    static const int32_t none[LINES];       /* no layer on: the BG layers on the sub screen under effect 9 */
    static int32_t field[LINES];
    uint8_t effect = g.line_effect[place];
    uint32_t lines = LINES - top;

    if (!has_lines(&g, effect) || top >= LINES)
        return;
    switch (drives(effect)) {
    case DRIVES_MAIN_LAYERS:
        send_layers(effect == LINES_SPRITE_BAND ? &g.sprite_band
                    : level_layers(effect == LINES_LEVEL6_LAYERS ? LEVEL6_LAYERS_LINES : LEVEL11_LAYERS_LINES),
                    NSHVC_LINE_MAIN, NSHVC_LINE_SPRITES_MAIN, top, lines);
        break;
    case DRIVES_SUB_LAYERS:
        for (int k = 0; k < 4; k++)
            nshvc_lines(top, lines, (nshvc_line_field)(NSHVC_LINE_SUB + k), none);
        nshvc_lines(top, lines, NSHVC_LINE_SPRITES_SUB, g.lower_sprites);
        break;
    case DRIVES_MODE: {
        const LinesMode *m = mode_of(&g, effect);

        nshvc_lines(top, lines, NSHVC_LINE_MODE, m->mode);
        nshvc_lines(top, lines, NSHVC_LINE_BG3_PRIORITY, m->bg3_priority);
        for (int k = 0; k < 4; k++)
            nshvc_lines(top, lines, (nshvc_line_field)(NSHVC_LINE_TILE_SIZE + k), m->tile_size[k]);
        break;
    }
    case DRIVES_WINDOW1:
    case DRIVES_WINDOW2:
        send_window(place, effect, top, lines);
        break;
    case DRIVES_BG2_X:
    case DRIVES_BG3_Y:
        send_scroll(place, effect, top, lines);
        break;
    case DRIVES_FIXED_COLOUR: {
        /* the channels the bands set; the others the frame's */
        const LinesColour *c = &g.colour_bands;

        for (uint32_t i = 0; i < lines; i++)
            field[i] = (c->red[i] < 0 ? g.fixed_red : c->red[i]) | (c->green[i] < 0 ? g.fixed_green : c->green[i]) << 5 |
                       (c->blue[i] < 0 ? g.fixed_blue : c->blue[i]) << 10;
        nshvc_lines(top, lines, NSHVC_LINE_FIXED, field);
        break;
    }
    case DRIVES_BG34_WINDOW_USE:
        /* BG3's and BG4's window use: the bands', with the frame's logic */
        for (int layer = 2; layer < 4; layer++) {
            for (uint32_t i = 0; i < lines; i++)
                field[i] = g.text_band_use[layer - 2][i] | (g.window_logic[layer] & 3) << 4;
            nshvc_lines(top, lines, (nshvc_line_field)(NSHVC_LINE_WIN_USE + layer), field);
        }
        break;
    default: {
        static int told;

        if (!told) {
            told = 1;
            fprintf(stderr, "video: per-line effect %u in place %d sets nothing\n", effect, place);
        }
        break;
    }
    }
}

void video_lines_send(uint32_t top)
{
    for (int place = 1; place < LINE_PLACES; place++)
        if (g.line_effects_on & LINES_ON(place))
            send_place(place, top);
}

int video_lines_tile_mode(void)
{
    for (int place = 1; place < LINE_PLACES; place++) {
        uint8_t effect;

        if (shown(&g, place, &effect) && drives(effect) == DRIVES_MODE && has_lines(&g, effect) &&
            mode_of(&g, effect)->other_mode != 0xFF)
            return mode_of(&g, effect)->other_mode;
    }
    return 1;
}

/* whether a mode effect that is shown puts any line in mode `mode` (offset-per-tile is drawn only on such lines) */
int video_lines_have_mode(int mode)
{
    for (int place = 1; place < LINE_PLACES; place++) {
        uint8_t effect;

        if (shown(&g, place, &effect) && drives(effect) == DRIVES_MODE && has_lines(&g, effect) &&
            mode_of(&g, effect)->modes >> mode & 1)
            return 1;
    }
    return 0;
}

static int sets_window(uint8_t effect)
{
    return drives(effect) == DRIVES_WINDOW1 || drives(effect) == DRIVES_WINDOW2;
}

/* the developer's (between.c, ALADDIN_DEV_STEPS) and the windows' steps: a hash of the window edges each line shows,
   from the effects that set them, and of the frame's own window edges */
uint32_t video_lines_windows_hash(void)
{
    static uint32_t value[LINES];
    uint32_t h = 2166136261u;

    for (int k = 0; k < 4; k++)
        h = (h ^ g.window_edges[k]) * 16777619u;
    for (int place = 1; place < LINE_PLACES; place++) {
        uint8_t effect;
        int has;

        if (!shown(&g, place, &effect) || !sets_window(effect))
            continue;
        has = has_lines(&g, effect);
        if (has)
            window_values(&g, effect, value);
        for (int i = 0; i < LINES; i++)
            h = (h ^ (has ? value[i] : 0xFFFFFFFFu)) * 16777619u;
    }
    return h;
}

/* the developer's (between.c, ALADDIN_DEV_STEP_CHECK): the window edges a picture shows, eased: the frame's four in
   value[0..3], then each window effect's lines (up to two effects, LINES each; 0xFFFFFFFF on a line it does not
   set), and in far[] the lines whose step was too far to ease (a line of window appearing or going) */
void video_lines_windows_sample(uint32_t value[4 + 2 * LINES], uint8_t far[4 + 2 * LINES])
{
    static uint32_t v[LINES];
    uint8_t e[4];
    int k = 0;
    const GameState *p, *w, *n;
    float pf, at;

    memset(far, 0, 4 + 2 * LINES);
    video_window_edges(e);
    for (int j = 0; j < 4; j++)
        value[j] = e[j];
    if (between_windows(&p, &pf, &w, &n, &at) && at < 1.0f)
        for (int j = 0; j < 4; j++) {
            int d = (uint8_t)(n->window_edges[j] - w->window_edges[j]);  /* the shorter way round, as between_ease */

            d = d >= 128 ? d - 256 : d;
            far[j] = (uint8_t)(d > 64 || d < -64);
        }
    for (int j = 4; j < 4 + 2 * LINES; j++)
        value[j] = 0xFFFFFFFFu;
    for (int place = 1; place < LINE_PLACES && k < 2; place++) {
        uint8_t effect;

        if (!shown(&g, place, &effect) || !sets_window(effect))
            continue;
        if (has_lines(&g, effect)) {
            window_values(&g, effect, v);
            window_far = far + 4 + k * LINES;
            window_track(place, effect, v, LINES);
            window_far = NULL;
            for (int i = 0; i < LINES; i++)
                value[4 + k * LINES + i] = v[i];
        }
        k++;
    }
}

/* the developer's (between.c, ALADDIN_DEV_STEPS): a hash of the colour bands' lines, when shown */
uint32_t video_lines_colour_hash(void)
{
    uint32_t h = 2166136261u;

    for (int place = 1; place < LINE_PLACES; place++) {
        uint8_t effect;

        if (!shown(&g, place, &effect) || effect != LINES_COLOUR_BANDS)
            continue;
        for (int i = 0; i < LINES; i++)
            h = (h ^ (uint8_t)g.colour_bands.red[i] ^ (uint32_t)(uint8_t)g.colour_bands.green[i] << 8 ^
                 (uint32_t)(uint8_t)g.colour_bands.blue[i] << 16) * 16777619u;
    }
    return h;
}

/* ---- the places, for the effects ---- */

void line_effect_set(int place, LineEffect effect)
{
    g.line_effect[place] = (uint8_t)effect;
}

void line_effect_show(int place)
{
    g.line_effects_on |= (uint8_t)LINES_ON(place);
}

void line_effect_hide(int place)
{
    g.line_effects_on &= (uint8_t)~LINES_ON(place);
}

/*
 * A window's row, as the circle and the waves write theirs (a row a line).
 * The original's tables for them are two runs of 127 lines, a pair of bytes
 * a line, the second run from the next page: so row 127 is never shown, and
 * line 127 on shows the row after its own (the circle's lower half drawn a
 * line higher). Rows past line 223's are not shown.
 */
#define WINDOW_ROWS_RUN 127

void lines_window_row_set(LinesWindow *w, unsigned row, uint8_t left, uint8_t right)
{
    unsigned line = row < WINDOW_ROWS_RUN ? row : row - 1;

    if (row == WINDOW_ROWS_RUN || line >= LINES)
        return;
    w->left[line] = left;
    w->right[line] = right;
}

/* an effect's lines made, or not (it sets nothing) */
void line_effect_made(LineEffect effect, int made)
{
    if (made)
        g.line_effects_made |= 1u << effect;
    else
        g.line_effects_made &= ~(1u << effect);
}

/* every per-line effect hidden (the original's $03B6 cleared); what each place holds is kept */
void LineEffectsOff(void)
{
    g.line_effects_on = 0;
}

/* ---- the levels' own (their screen set-ups, level/level_screen_setups.c) ---- */

/* level 6's: the main screen's layers from its table, and the drifting backdrop bands (ParallaxDrift's), both shown
   alone */
void Level6LinesSetUp(void)
{
    line_effect_set(LINES_PLACE_LEVEL, LINES_LEVEL6_LAYERS);
    line_effect_set(LINES_PLACE_DRIFT, LINES_BACKDROP_BANDS);
    parallax_drift_bands_set();
    g.line_effects_on = (uint8_t)(LINES_ON(LINES_PLACE_LEVEL) | LINES_ON(LINES_PLACE_DRIFT));
}

/* level $11's three tables (its modes, BG3's y and the main screen's layers) in places 1-3, set up and not shown:
   kind $81's scene shows them */
void Level11LinesSetUp(void)
{
    line_effect_set(LINES_PLACE_LEVEL, LINES_LEVEL11_MODE);
    line_effect_set(LINES_PLACE_LEVEL + 1, LINES_LEVEL11_BG3_Y);
    line_effect_set(LINES_PLACE_LEVEL + 2, LINES_LEVEL11_LAYERS);
}

/* the backdrop's bands (BandTable's, video/parallax.c) on BG2's x, shown alone: levels 0, 2 and 3's */
void BackdropBandsShow(void)
{
    line_effect_set(LINES_PLACE_BACKDROP, LINES_BACKDROP_BANDS);
    g.line_effects_on = (uint8_t)LINES_ON(LINES_PLACE_BACKDROP);
}
