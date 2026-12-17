/*
 * nmi.c: the game's per-frame work around the tasks' turns (plan, "The
 * loop"): the frame's tick before them, the picture sent after them. The
 * original did this in its vertical-blank interrupt; here it is two calls
 * of the update.
 */
#include "system/state.h"
#include "system/system.h"
#include "system/task.h"
#include "system/unconverted.h"

/*
 * @routine 80:8111 FrameTick
 * WHAT IT DOES: The frame's tick, each frame the per-frame work is on:
 * the frame count up; every waiting task counted down, one whose count runs
 * out made ready; the next sound command sent. Its picture work comes at
 * the end of the update before (FramePictureSend).
 * HOW: The original's second count ($032A) told its scheduler to scan from
 * slot 0 again after the NMI; each update's scheduler pass starts there.
 */
void FrameTick(void)
{
    if (!g.frame_work_on)
        return;
    g.frame_count++;
    tasks_count_down();
    SoundCommandSend();
}

/*
 * The frame's picture sent (80:8111, from ScrollRegistersWrite to
 * Mode7MatrixWrite): what the tasks changed, written to the engine's objects,
 * and the fields the picture reads (video_vblank). It also makes the table
 * moves of 80:8721 WramMovesRun, which only video/'s window effects queue.
 * The IRQ (80:8332) is the split in draw (video/).
 */
void FramePictureSend(void)
{
    if (g.frame_work_on)
        video_vblank();
}
