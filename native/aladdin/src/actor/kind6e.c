/*
 * kind6e.c: actor kind $6E, drawn as the picture of the backdrop layer,
 * not as sprites: by its +$07, 0 a spawner of the others, 1 and 2 one that
 * rises and glides right and then speeds off, 3 one that slows and speeds
 * by a list of pairs. Its picture's frames are uploads cycled from a table,
 * and the backdrop is shown, scrolled to put the picture where the actor
 * is, only while it is near.
 */
#include <stdio.h>

#include "actor/actor_a.h"
#include "audio/sound.h"
#include "data/actor_a_tables.h"
#include "player/player.h"
#include "video/video.h"

int Kind70Start(Actor *a);      /* kind $70's start (kind70_start.c): this kind's second entry */

/* its own bytes: kind_own.h's Kind6EOwn */
static Kind6EOwn *own(Actor *a) { return &a->own.k6e; }

#define LAYERS_WITH_BACKDROP 0x17   /* BG1, BG2, BG3 and sprites */
#define LAYERS_NO_BACKDROP 0x15     /* BG1, BG3 and sprites */

enum {
    SPAWN = ACTOR_RESUME_OWN,   /* the spawner: each frame */
    RISE,                       /* a flyer: rising */
    GLIDE,                      /* gliding right, $30 frames */
    SPEED,                      /* speeding off until the layers are $15 */
    DECELERATE,                 /* the pairs: slowing to a stop */
    ACCELERATE                  /* the pairs: speeding up */
};

/*
 * @routine 83:F211 ActorStepRight3
 * WHAT IT DOES: Moves the actor 3 pixels to the right.
 */
static void ActorStepRight3(Actor *a)
{
    a->x = with_pixels(a->x, (uint16_t)(pixels(a->x) + 3));
}

/* the sound, the picture and the flags a mover starts with */
static void mover_start(Actor *a)
{
    own(a)->picture_at = 0;
    own(a)->picture_time = 0;
    SoundQueueAdd(0x2A);
    own(a)->sound_time = 0x9D;
    own(a)->quiet = 0;
    a->flags = 0x80;
}

/* the speeding off's frame: speed, ramp, gravity, flight, the step right */
static int speed_off_frame(Actor *a)
{
    uint16_t ramp;

    ActorAccelerateX(a);
    if ((uint16_t)a->speed_x > 0x0200)
        a->speed_x = (a->speed_x & ~0xFFFF) | 0x0200;
    ramp = (uint16_t)(own(a)->ramp + 0x0080);
    if (ramp > 0x3000)
        ramp = 0x3000;
    own(a)->ramp = ramp;
    a->accel_y = (uint8_t)(ramp >> 8);
    ActorFly(a);
    ActorStepRight3(a);
    if (g.main_layers == LAYERS_NO_BACKDROP)
        return ActorEndPlaced(a);
    return 1;
}

/*
 * @routine 83:F049 Kind6EStart
 * WHAT IT DOES: Actor kind $6E, the backdrop picture: by its +$07, 0 a
 * spawner that makes a kind $6E child each time the view's scroll passes the
 * next point of its list (at the range point, with the list's +$07 and
 * slot); 1 and 2 one that rises on a motion preset by +$07 and glides right
 * 3 pixels a frame, then speeds off right (its acceleration and gravity
 * ramping up) until the main screen's layers are $15 and ends; 3 one that
 * slows and speeds by a list of pairs, turning each time, then a sound and
 * ends. (The original's copier tests, reading and writing cartridge RAM
 * that this cartridge lacks, find none here.) Its second entry (83:F296)
 * goes on as kind $70's start.
 */
int Kind6EStart(Actor *a)
{
    switch (a->resume) {
    case ACTOR_START:
        switch (a->spawn_byte) {
        case 0:
            a->flip = 0;
            own(a)->step = 0;
            g.layers[1].scroll_x = with_pixels(g.layers[1].scroll_x,
                                               (uint16_t)((pixels(g.layers[1].scroll_x) & 0x00FF) | 0x0100));
            VideoUploadNumbered(1);
            a->resume = SPAWN;
            return 1;
        case 1:
        case 2:
            mover_start(a);
            ActorMotionPreset(a, k6e_motion(a->spawn_byte));
            a->resume = RISE;
            return 1;
        case 3:
            own(a)->picture_at = 0;
            own(a)->picture_time = 0;
            own(a)->pairs_at = 0;
            SoundQueueAdd(0x2A);
            own(a)->sound_time = 0x9D;
            own(a)->quiet = 0;
            a->flags = 0x80;
            a->facing = 0;
            ActorSpeedXSet(a, 0x45);
            a->accel_x = k6e_pair(own(a)->pairs_at++);
            a->resume = DECELERATE;
            return 1;
        default: {
            static int told;

            /* past the table's four ways: the original jumps where the next words point */
            if (!told++)
                fprintf(stderr, "Kind6EStart: way %u (past its table) not converted\n", a->spawn_byte);
            a->resume = ACTOR_RESUME_OWN + 100;
            return 1;
        }
        }
    case ACTOR_START_SECOND:
        return ActorRunAs(a, Kind70Start, ACTOR_START);
    case SPAWN: {
        K6ESpawn s = k6e_spawn(own(a)->step);

        if (pixels(g.layers[0].scroll_x) < s.scroll_x)
            return 1;
        a->x = with_pixels(a->x, g.range_x);
        a->y = with_pixels(a->y, g.range_y);
        a->spawn_byte = s.byte07;
        a->spawn_at = s.slot;
        (void)ActorSpawnShared(a, 0x6E);
        own(a)->step += 4;
        return 1;
    }
    case RISE:
        ActorFly(a);
        ActorStepRight3(a);
        if (a->speed_y < 0)
            return 1;
        own(a)->step = 0x30;
        a->resume = GLIDE;
        return 1;
    case GLIDE:
        ActorStepRight3(a);
        if (--own(a)->step)
            return 1;
        own(a)->quiet++;
        SoundQueueAdd(0x2B);
        a->speed_x = 0;
        own(a)->ramp = 0;
        a->accel_x = 0x10;
        a->resume = SPEED;
        return 1;
    case SPEED:
        return speed_off_frame(a);
    case DECELERATE:
        ActorDecelerateX(a);
        ActorMoveX(a);
        ActorStepRight3(a);
        if (wrap24((uint32_t)a->speed_x))
            return 1;
        a->facing ^= 0x01;
        own(a)->step = k6e_pair(own(a)->pairs_at++);
        a->resume = ACCELERATE;
        return 1;
    case ACCELERATE:
        ActorAccelerateX(a);
        ActorMoveX(a);
        ActorStepRight3(a);
        if (--own(a)->step)
            return 1;
        if (!k6e_pair((uint8_t)(own(a)->pairs_at + 1))) {
            SoundQueueAdd(0x23);
            return ActorEndPlaced(a);
        }
        a->accel_x = k6e_pair(own(a)->pairs_at++);
        a->resume = DECELERATE;
        return 1;
    default:
        return 1;
    }
}

/*
 * @routine 83:F225 BackdropPictureStep
 * WHAT IT DOES: Plays the actor's picture on by a frame of time: when the
 * picture's frame has run its time, the next one (after the last, the
 * first) is written to the backdrop picture (an upload by number).
 */
static void BackdropPictureStep(Actor *a)
{
    uint8_t at;

    if (--own(a)->picture_time < 0x80)
        return;
    at = (uint8_t)(own(a)->picture_at + 2);
    if (k6e_frame((uint8_t)(at - 1)) & 0x80)
        at = 0;
    own(a)->picture_time = k6e_frame((uint8_t)(at + 1)) & 0x7F;
    VideoUploadNumbered(k6e_frame(at));
    own(a)->picture_at = at;
}

/* whether `mine` is within 256 of `from` (either side) */
static bool near_point(uint16_t mine, uint16_t from)
{
    return (uint16_t)(mine - from + 0x0100) < 0x0200;
}

/*
 * @routine 83:F244 BackdropActorShow
 * WHAT IT DOES: Shows the backdrop, with the actor's picture on it, while
 * the actor is within 256 pixels of the range point on both axes: the
 * backdrop is scrolled to put its point (128, 128) where the actor is on
 * the screen (the play field's scroll less the actor's pixels plus 128,
 * turned round). Farther away the backdrop is not shown.
 */
static void BackdropActorShow(const Actor *a)
{
    uint16_t x = pixels(a->x), y = pixels(a->y);

    if (near_point(x, g.range_x) && near_point(y, g.range_y)) {
        g.layers[1].scroll_x = with_pixels(g.layers[1].scroll_x,
                                           (uint16_t)(0 - (uint16_t)(x - pixels(g.layers[0].scroll_x) - 0x0080)));
        g.layers[1].scroll_y = with_pixels(g.layers[1].scroll_y,
                                           (uint16_t)(0 - (uint16_t)(y - pixels(g.layers[0].scroll_y) - 0x0080)));
        g.main_layers = LAYERS_WITH_BACKDROP;
        return;
    }
    g.main_layers = LAYERS_NO_BACKDROP;
}

/*
 * @routine 83:F1D5 Kind6EWait
 * WHAT IT DOES: Kind $6E's wait: a sound ($33) every 63 frames while its
 * +$49 is clear; its backdrop picture stepped and shown; touching the test
 * box (moved by its variant's offset for the test) while the player can be
 * hit, the player enters state $8C. (Its flags bit 6 is clear in play, so
 * the touch never meets.)
 */
int Kind6EWait(Actor *a)
{
    uint16_t x;

    if (!own(a)->quiet && !--own(a)->sound_time) {
        own(a)->sound_time = 0x3F;
        SoundQueueAdd(0x33);
    }
    BackdropPictureStep(a);
    BackdropActorShow(a);
    x = pixels(a->x);
    own(a)->kept_x = x;
    a->x = with_pixels(a->x, (uint16_t)(x + k6e_touch_dx(a->spawn_byte)));
    if (ActorHitsTestBoxIfPlayerFree(a))
        (void)PlayerEnter8CFacing(a);
    a->x = with_pixels(a->x, own(a)->kept_x);
    return ACTOR_GOES_ON;
}
