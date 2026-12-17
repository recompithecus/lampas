/*
 * menu_art.c: the menu's pictures (menu_art.h).
 *
 * The text is the game's 8 x 8 text tiles (unpack set 1, the options screen's; a tile's number is the character's ASCII)
 * and the hand is the options screen's cursor (tiles $7E, $02-$04, $12-$14), coloured with the palettes that screen loads
 * (set $08: the gold of its items, the cream, the pink of its title, the glove's blue). The frame, the controls list's bars
 * and its cells are drawn from the gold's colours.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "data/data.h"
#include "pause/menu_art.h"

#define FONT_BYTES 4096                 /* the text tiles: 256 of 16 bytes, 2 bits a pixel */
#define FONT_SET 1                      /* the unpack set the options screen puts at $5000 */
#define PALETTE_SET 0x08                /* the options screen's text palettes: 0 glove, 1 cream, 2 gold, 3 pink */

enum { PAL_GLOVE, PAL_CREAM, PAL_GOLD, PAL_PINK };

static uint8_t font[FONT_BYTES];
static uint32_t colour[4][4];           /* [palette][pixel value]; 0 is see-through */
static int ready;

/* the controls list: a heading line, then a row for each action, its name at the left and its cells at the right (the
   key's, where listed, then the controller button's), the chosen row lit across the list and its chosen cell framed */
#define LIST_X 20
#define LIST_W (MENU_W - 2 * LIST_X)
#define HEAD_Y 38
#define ROW_Y(r) (50 + 16 * (r))
#define ROW_H 16
#define ACTION_X 32
#define CELL_W 84
#define CELL_H 14
#define CELL_X(col) ((col) == MENU_COL_KEY ? 152 : 244)
#define ROW_LIT 0xFF3A2010u             /* the chosen row's bar */
#define CELL_FILL 0xFF100804u
#define HINT_Y 208
#define ITEM_Y(row) (226 + 17 * (row))
#define ITEM_HAND_X(col) ((col) ? 190 : 34)
#define ITEM_TEXT_X(col) ((col) ? 220 : 64)
#define ITEM_W 138
#define ITEM_H 16

static uint32_t rgb(uint16_t c)
{
    unsigned r = c & 31u, g = c >> 5 & 31u, b = c >> 10 & 31u;

    return 0xFF000000u | ((r * 255u + 15u) / 31u) << 16 | ((g * 255u + 15u) / 31u) << 8 | ((b * 255u + 15u) / 31u);
}

#define FILL 0.94f                      /* of the safe area the panel may take, each way */
#define MAX_D 6                         /* image pixels to a game pixel, at most (a bigger window scales these) */

void menu_art_layout(float l, float t, float w, float h, float *scale, int *d, float *ox, float *oy)
{
    float s = fminf(w * FILL / MENU_W, h * FILL / MENU_H);

    if (s >= 1)
        s = floorf(s);
    *scale = s;
    *d = s < 1 ? 1 : (int)s > MAX_D ? MAX_D : (int)s;
    *ox = floorf(l + (w - MENU_W * s) / 2);
    *oy = floorf(t + (h - MENU_H * s) / 2);
}

void menu_art_start(void)
{
    UnpackSetEntry u;
    int p, v;

    if (ready)
        return;
    ready = 1;
    u = unpack_set(FONT_SET);
    memset(font, 0, sizeof font);
    if (u.graphics.length <= FONT_BYTES)
        memcpy(font, u.graphics.bytes, u.graphics.length);
    for (p = 0; p < 4; p++)
        for (v = 0; v < 4; v++)
            colour[p][v] = v ? rgb(palette_load_colour(PALETTE_SET, (uint16_t)(p * 4 + v))) : 0;
}

/* ---- drawing, in game pixels ---- */

typedef struct { uint32_t *px; int d; } Art;

static void rect(Art *a, int x, int y, int w, int h, uint32_t c)
{
    int i, j, W = MENU_W * a->d, H = MENU_H * a->d;

    for (j = y * a->d; j < (y + h) * a->d && j < H; j++)
        for (i = x * a->d; i < (x + w) * a->d && i < W; i++)
            if (i >= 0 && j >= 0)
                a->px[j * W + i] = c;
}

static void dot(Art *a, int x, int y, uint32_t c) { rect(a, x, y, 1, 1, c); }

/* a text tile at game pixel (x, y), each of its pixels s game pixels square */
static void tile(Art *a, int t, int pal, int x, int y, int s)
{
    int r, c;

    for (r = 0; r < 8; r++) {
        uint8_t lo = font[t * 16 + 2 * r], hi = font[t * 16 + 2 * r + 1];

        for (c = 0; c < 8; c++) {
            int v = (lo >> (7 - c) & 1) | (hi >> (7 - c) & 1) << 1;

            if (v)
                rect(a, x + c * s, y + r * s, s, s, colour[pal][v]);
        }
    }
}

/* the text tiles are the original's: its punctuation is not at ASCII's places (tiles $21-$2F: $ L ' ! ? ; : , . " ( ) X - =) */
static int font_tile(int ch)
{
    switch (ch) {
    case '\'': return 0x23;
    case '!': return 0x24;
    case '?': return 0x25;
    case ';': return 0x26;
    case ':': return 0x27;
    case ',': return 0x28;
    case '.': return 0x29;
    case '"': return 0x2A;
    case '(': return 0x2B;
    case ')': return 0x2C;
    case '-': return 0x2E;
    case '=': return 0x2F;
    default: return ch;
    }
}

static void text(Art *a, const char *s, int pal, int x, int y, int scale)
{
    for (; *s; s++, x += 8 * scale) {
        int ch = (unsigned char)*s;

        if (ch >= 'a' && ch <= 'z')
            ch -= 32;
        ch = font_tile(ch);
        if (ch != ' ')
            tile(a, ch, pal, x, y, scale);
    }
}

static int text_w(const char *s) { return (int)strlen(s) * 8; }

/* the options screen's cursor: a hand pointing right, 24 x 24, its top left at (x, y) */
static void hand(Art *a, int x, int y)
{
    tile(a, 0x7E, PAL_GLOVE, x + 8, y, 1);
    tile(a, 0x02, PAL_GOLD, x, y + 8, 1);
    tile(a, 0x03, PAL_GLOVE, x + 8, y + 8, 1);
    tile(a, 0x04, PAL_GLOVE, x + 16, y + 8, 1);
    tile(a, 0x12, PAL_GOLD, x, y + 16, 1);
    tile(a, 0x13, PAL_GLOVE, x + 8, y + 16, 1);
    tile(a, 0x14, PAL_GLOVE, x + 16, y + 16, 1);
}

/* ---- the frame ---- */

static void frame(Art *a, int x, int y, int w, int h, uint32_t outer, uint32_t mid, uint32_t light)
{
    rect(a, x, y, w, 1, outer); rect(a, x, y + h - 1, w, 1, outer);
    rect(a, x, y, 1, h, outer); rect(a, x + w - 1, y, 1, h, outer);
    rect(a, x + 1, y + 1, w - 2, 1, mid); rect(a, x + 1, y + h - 2, w - 2, 1, mid);
    rect(a, x + 1, y + 1, 1, h - 2, mid); rect(a, x + w - 2, y + 1, 1, h - 2, mid);
    rect(a, x + 2, y + 2, w - 4, 1, light); rect(a, x + 2, y + h - 3, w - 4, 1, light);
    rect(a, x + 2, y + 2, 1, h - 4, light); rect(a, x + w - 3, y + 2, 1, h - 4, light);
    rect(a, x + 3, y + 3, w - 6, 1, outer); rect(a, x + 3, y + h - 4, w - 6, 1, outer);
    rect(a, x + 3, y + 3, 1, h - 6, outer); rect(a, x + w - 4, y + 3, 1, h - 6, outer);
}

void menu_art_panel(uint32_t *px, int d, const char *title)
{
    Art a = { px, d };
    uint32_t dark, mid, light;
    int i;

    menu_art_start();
    dark = colour[PAL_GOLD][3], mid = colour[PAL_GOLD][2], light = colour[PAL_GOLD][1];
    rect(&a, 0, 0, MENU_W, MENU_H, 0xF2080402u);
    frame(&a, 0, 0, MENU_W, MENU_H, dark, mid, light);
    for (i = 0; i < 4; i++) {           /* a stud in each corner, as the screens' flourishes close the corners */
        int x = i & 1 ? MENU_W - 10 : 5, y = i & 2 ? MENU_H - 10 : 5;

        rect(&a, x, y, 5, 5, dark);
        rect(&a, x + 1, y + 1, 3, 3, mid);
        dot(&a, x + 2, y + 2, light);
    }
    text(&a, title, PAL_PINK, (MENU_W - text_w(title) * 2) / 2, 10, 2);
    rect(&a, 20, 30, MENU_W - 40, 1, dark);
    rect(&a, 20, 31, MENU_W - 40, 1, mid);
}

void menu_art_text(uint32_t *px, int d, const char *s, int pal, int x, int y, int scale)
{
    Art a = { px, d };

    menu_art_start();
    text(&a, s, pal, x, y, scale);
}

int menu_art_text_w(const char *s) { return text_w(s); }

void menu_art_hand(uint32_t *px, int d, int x, int y)
{
    Art a = { px, d };

    menu_art_start();
    hand(&a, x, y);
}

void menu_art_box(uint32_t *px, int d, int x, int y, int w, int h, int bright)
{
    Art a = { px, d };

    menu_art_start();
    frame(&a, x, y, w, h, colour[PAL_GOLD][3], bright ? colour[PAL_CREAM][2] : colour[PAL_GOLD][2], bright ? colour[PAL_CREAM][1] : colour[PAL_GOLD][1]);
}

void menu_art_blit(uint32_t *px, int d, int x, int y, const uint32_t *src, int w, int h)
{
    Art a = { px, d };
    int i, j;

    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            rect(&a, x + i, y + j, 1, 1, src[j * w + i]);
}

void menu_art_static(uint32_t *px, int d)
{
    Art a = { px, d };

    menu_art_panel(px, d, "PAUSED");
    rect(&a, 20, 203, MENU_W - 40, 1, colour[PAL_GOLD][3]);
    rect(&a, 20, 204, MENU_W - 40, 1, colour[PAL_GOLD][2]);
}

/* ---- the dynamic picture ---- */

/* a row's cell at (x, y): framed in the gold's dark, or its light and mid when chosen, its text centred */
static void cell(Art *a, int x, int y, const char *s, int pal, int on)
{
    int in = on ? 2 : 1;

    rect(a, x, y, CELL_W, CELL_H, on ? colour[PAL_GOLD][1] : colour[PAL_GOLD][3]);
    if (on)
        rect(a, x + 1, y + 1, CELL_W - 2, CELL_H - 2, colour[PAL_GOLD][2]);
    rect(a, x + in, y + in, CELL_W - 2 * in, CELL_H - 2 * in, CELL_FILL);
    text(a, s, pal, x + (CELL_W - text_w(s)) / 2, y + (CELL_H - 8) / 2, 1);
}

static void item_text(int item, const MenuView *v, char *out, size_t n)
{
    switch (item) {
    case MENU_RESUME: strncpy(out, "RESUME", n); break;
    case MENU_DEFAULTS: strncpy(out, "DEFAULTS", n); break;
    case MENU_SAVE: strncpy(out, "SAVE MENU", n); break;
    case MENU_MUSIC: strncpy(out, v->music_on ? "MUSIC ON" : "MUSIC OFF", n); break;
    case MENU_FULL: strncpy(out, v->full_on ? "FULL SCREEN ON" : "FULL SCREEN OFF", n); break;
    default: strncpy(out, v->quit_asked ? "REALLY QUIT" : "QUIT", n); break;
    }
    out[n - 1] = 0;
}

static void item_place(int item, int *col, int *row)
{
    /* RESUME and DEFAULTS; SAVE MENU and FULL SCREEN; QUIT */
    *col = (item == MENU_DEFAULTS || item == MENU_FULL || item == MENU_MUSIC);
    *row = item >= MENU_QUIT ? 2 : item >= MENU_SAVE;
}

void menu_art_dynamic(uint32_t *px, int d, const MenuView *v)
{
    Art a = { px, d };
    char buf[24];
    int i, c, first = v->keys ? MENU_COL_KEY : MENU_COL_CTL;

    menu_art_start();
    text(&a, "ACTION", PAL_PINK, ACTION_X, HEAD_Y, 1);
    for (c = first; c <= MENU_COL_CTL; c++) {
        const char *h = c == MENU_COL_KEY ? "KEY" : "BUTTON";

        text(&a, h, PAL_PINK, CELL_X(c) + (CELL_W - text_w(h)) / 2, HEAD_Y, 1);
    }
    rect(&a, LIST_X, ROW_Y(0) - 3, LIST_W, 1, colour[PAL_GOLD][3]);
    for (i = 0; i < v->rows && i < MENU_ROWS; i++) {
        int y = ROW_Y(i), on = v->chosen == i;

        if (on)
            rect(&a, LIST_X, y, LIST_W, ROW_H, ROW_LIT);
        text(&a, v->action[i], on ? PAL_CREAM : PAL_GOLD, ACTION_X, y + (ROW_H - 8) / 2, 1);
        for (c = first; c <= MENU_COL_CTL; c++) {
            int asked = v->asking == i && v->col == c;

            cell(&a, CELL_X(c), y + (ROW_H - CELL_H) / 2, asked ? "PRESS" : c == MENU_COL_KEY ? v->key[i] : v->ctl[i],
                 asked ? PAL_PINK : PAL_CREAM, on && v->col == c);
        }
    }
    text(&a, v->hint, PAL_CREAM, (MENU_W - text_w(v->hint)) / 2, HINT_Y, 1);
    for (i = MENU_RESUME; i < MENU_ITEMS; i++) {
        int col, row;

        if (i == MENU_FULL && !v->full_offered)
            continue;
        item_place(i, &col, &row);
        item_text(i, v, buf, sizeof buf);
        text(&a, buf, v->chosen == i ? PAL_CREAM : PAL_GOLD, ITEM_TEXT_X(col), ITEM_Y(row), 1);
        if (v->chosen == i)
            hand(&a, ITEM_HAND_X(col), ITEM_Y(row) - 8);
    }
}

int menu_art_item_at(float x, float y, int rows, int keys, int full_offered, int *col)
{
    int i;

    *col = MENU_COL_CTL;
    for (i = MENU_RESUME; i < MENU_ITEMS; i++) {
        int c, r;

        if (i == MENU_FULL && !full_offered)
            continue;
        item_place(i, &c, &r);
        if (x >= ITEM_HAND_X(c) && x < ITEM_HAND_X(c) + ITEM_W && y >= ITEM_Y(r) - 8 && y < ITEM_Y(r) - 8 + ITEM_H + 2)
            return i;
    }
    if (x < LIST_X || x >= LIST_X + LIST_W || y < ROW_Y(0))
        return -1;
    for (i = 0; i < rows && i < MENU_ROWS; i++)
        if (y < ROW_Y(i) + ROW_H) {
            /* the key's cell from the left edge to half way between the two cells */
            if (keys && x * 2 < CELL_X(MENU_COL_KEY) + CELL_W + CELL_X(MENU_COL_CTL))
                *col = MENU_COL_KEY;
            return i;
        }
    return -1;
}
