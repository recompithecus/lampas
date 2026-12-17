/*
 * display.c: switching the per-frame work and the screen: the fields the
 * loop and draw read.
 */
#include "system/state.h"
#include "system/system.h"

/*
 * @routine 81:969F FrameWorkOn
 * WHAT IT DOES: Turns the per-frame work on: from the next update the
 * frame's tick and picture (system/nmi.c) run again.
 */
void FrameWorkOn(void)
{
    g.frame_work_on = 1;
}

/*
 * @routine 81:96A8 FrameWorkOff
 * WHAT IT DOES: Turns the per-frame work off while a screen is set up. No
 * task waits while it is off (it would wait for ever), so no update starts
 * with it off on the boot path.
 */
void FrameWorkOff(void)
{
    g.frame_work_on = 0;
}

/*
 * @routine 81:96B1 ScreenBlank
 * WHAT IT DOES: Blanks the screen now (forced blank), keeping the
 * brightness.
 */
void ScreenBlank(void)
{
    g.blank = 1;
}

/*
 * @routine 81:96C5 ScreenFullBright
 * WHAT IT DOES: Shows the screen at full brightness from the next picture.
 */
void ScreenFullBright(void)
{
    g.blank = 0;
    g.brightness = 15;
}
