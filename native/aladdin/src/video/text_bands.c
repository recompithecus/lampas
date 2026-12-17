/*
 * text_bands.c: a screen of text shown band by band (the ending's text): a
 * page of lines written to the text tilemap, and the bands' window bytes
 * handed to the per-line effect LINES_TEXT_BANDS (place 5) a frame at a
 * time.
 */
#include "data/video_tables.h"
#include "system/state.h"
#include "system/task.h"
#include "video/video.h"
#include "video/video_internal.h"
#include "video/video_tasks.h"

#define BAND_PAIRS 4                /* the bands are set two at a time, over 4 steps */
#define BAND_STEP_FRAMES 4
#define BAND_SHOWN 0x00             /* a band's window byte: shown */
#define BAND_MASKED 0x08            /* masked */
#define CONCEAL_WAIT_FRAMES 40

/*
 * @routine 82:B270 TextBandsCommit
 * WHAT IT DOES: Hands the text bands' window bytes to the picture: each
 * line's BG3 and BG4 window use, from the band the line is in.
 * HOW: The line's band from the cartridge's table ($80:CEEF, decoded in
 * data/video_tables.c); the band's byte, BG3's use its low nibble and BG4's
 * its high, as the engine's bits (their logic is added as the picture is
 * drawn). (The original copied the bytes to the spare of two buffers and
 * pointed channel 5 at the table over it, $80:CEEF or $80:CF3B, by a flip.)
 */
void TextBandsCommit(void)
{
    const uint8_t *band = text_band_of_line();

    for (unsigned i = 0; i < PICTURE_LINES; i++) {
        uint8_t v = g.text_bands[band[i]];

        g.text_band_use[0][i] = video_window_use(v & 0x0F, 0);
        g.text_band_use[1][i] = video_window_use(v >> 4, 0);
    }
}

/* the text bands set up in their place (5) as they are, and shown */
void TextBandsShow(void)
{
    line_effect_set(LINES_PLACE_TEXT_BANDS, LINES_TEXT_BANDS);
    TextBandsCommit();
    line_effect_show(LINES_PLACE_TEXT_BANDS);
}

/*
 * @routine 82:B190 TextPageDraw
 * WHAT IT DOES: Writes a page of text into the text tilemap, each line at
 * the next place from the list, with the line's attribute byte, then has
 * the NMI upload the tilemap.
 * HOW: The page's first byte is its line count. Per line: the list's next
 * word is its tilemap offset; the line's attribute byte and length, then
 * its characters, each the low byte of a tilemap word whose high byte is
 * the attribute (a length of 0 is 256).
 */
void TextPageDraw(DataRef page, DataRef *places)
{
    unsigned lines = text_page_begin(&page);

    do {
        TextPageLine l = text_page_line(&page, places);
        unsigned word = l.at / 2u, n = l.length ? l.length : 256u;

        for (unsigned i = 0; i < n; i++, word++)
            if (word < 32 * 32)
                g.text_map[word] = text_cell((uint16_t)(l.chars[i] | l.attribute << 8));
    } while (--lines & 0xFF);
    g.text_map_upload++;
}

/* the two bands of pair `step` set to `value`, committed, then 4 frames */
static TaskRun band_pair(Task *t, uint8_t value)
{
    g.text_bands[text_band_row_a(t->own.text_bands.step)] = value;
    g.text_bands[text_band_row_b(t->own.text_bands.step)] = value;
    TextBandsCommit();
    return task_wait(t, BAND_STEP_FRAMES);
}

/*
 * @routine 82:B224 TextBandsReveal
 * WHAT IT DOES: Shows the text band by band from the middle out: a pair
 * of bands every 4 frames, over 4 steps. A waiting routine: TASK_GOES_ON
 * (the caller calls again at the same point) until it has finished.
 */
TaskRun TextBandsReveal(Task *t)
{
    uint16_t *at = task_enter(t);

    switch (*at) {
    case 0:
        t->own.text_bands.step = 0;
        *at = 1;
        return band_pair(t, BAND_SHOWN);
    case 1:
        if (++t->own.text_bands.step != BAND_PAIRS)
            return band_pair(t, BAND_SHOWN);
        break;
    }
    return task_return(t);
}

/*
 * @routine 82:B248 TextBandsConceal
 * WHAT IT DOES: Masks the text band by band from the outside in, a pair
 * of bands every 4 frames, then waits 40 frames. A waiting routine as
 * TextBandsReveal.
 */
TaskRun TextBandsConceal(Task *t)
{
    uint16_t *at = task_enter(t);

    switch (*at) {
    case 0:
        t->own.text_bands.step = BAND_PAIRS - 1;
        *at = 1;
        return band_pair(t, BAND_MASKED);
    case 1:
        if (t->own.text_bands.step--)
            return band_pair(t, BAND_MASKED);
        *at = 2;
        return task_wait(t, CONCEAL_WAIT_FRAMES);
    }
    return task_return(t);
}
