/*
 * kind5d.c: actor kind $5D of level 8, a cloud the Genie's head (kind
 * $5C) makes: it rises to its height (by Aladdin's lives and its number),
 * leaving sparkles; when Aladdin lands on it, it tells its maker, sinks
 * under him and rises again, and again when he leaves it. Once its maker
 * is gone, or he has landed, its wait routine runs its timed end.
 *
 * Its second entry in the record's table is 83:E352 Kind5DWait, its wait
 * routine, entered as code: it would return through the loop's caller.
 * Nothing sets a kind $5D's state bit 7 that this session has found; the
 * row names no second entry, so the loop reports it if it is ever reached.
 */
#include "actor/actor_own.h"
#include "actor/kinds_d.h"
#include "audio/sound.h"
#include "data/kinds_d_tables.h"
#include "player/player.h"

/* its own bytes: own.k5d (kind_own.h) */
static inline Kind5DOwn *own(Actor *a) { return &a->own.k5d; }

enum {
    RISE = ACTOR_RESUME_OWN,    /* each frame of its rise */
    WAIT_FIRST,                 /* waiting for him to land */
    SINK_FIRST,                 /* sinking under him */
    BACK_FIRST,                 /* rising back */
    WAIT_SECOND,                /* waiting for him to leave */
    SINK_SECOND,
    BACK_SECOND,
    IDLE                        /* 83:E30E Kind5DIdle: its timed end (its wait sends it here) */
};

/*
 * @routine 83:E3C1 Kind5DParentGone
 * WHAT IT DOES: Whether its maker (Actor.next, set by kind $5C) has gone:
 * its maker's +$4E. Also 83:E3BD Kind5DParentGoneLong, for kind $8B.
 */
uint8_t Kind5DParentGone(const Actor *a)
{
    return a->next->own.k5c.gone;
}

/*
 * @routine 83:E3AD Kind5DParentCheck
 * WHAT IT DOES: Once its maker has gone, starts its timed end (its wait's
 * step 2), if it has not started.
 */
static void parent_check(Actor *a)
{
    if (Kind5DParentGone(a) && own(a)->state < 2)
        own(a)->state = 2;
}

/*
 * @routine 83:E312 Kind5DLandTest
 * WHAT IT DOES: Whether Aladdin lands on it this frame (PlayerLandOnActor,
 * box $50): then sound $29 and its on 1; else on 0.
 */
static bool land_test(Actor *a)
{
    own(a)->on = 0;
    if (!PlayerLandOnActor(a, 0x50))
        return false;
    SoundQueueAdd(0x29);
    own(a)->on++;
    return true;
}

/*
 * @routine 83:E326 Kind5DSinkStep
 * WHAT IT DOES: A frame of the cloud sinking (ActorFlyAgainst) or, as
 * 83:E33C Kind5DRiseStep, rising back (ActorFly): its place kept first
 * (ActorKeepSpot), and Aladdin landed on it carried with it. Returns true
 * while its vertical speed's top byte is negative.
 */
static bool step(Actor *a, bool rising)
{
    bool landed = land_test(a);

    ActorKeepSpot(a);
    if (rising)
        ActorFly(a);
    else
        ActorFlyAgainst(a);
    if (landed)
        PlayerMoveWithActor(a);
    return (a->speed_y >> 16) & 0x80;
}

/* Its sink: preset $49, each frame a sinking step while the speed's top
   byte is not negative. */
static int sink(Actor *a, uint16_t at)
{
    ActorMotionPreset(a, 0x49);
    a->resume = at;
    return 1;
}

/* A wait for a change in his landing: true when it changed. */
static bool changed(Actor *a)
{
    parent_check(a);
    (void)land_test(a);
    return own(a)->on != own(a)->was_on;
}

/*
 * @routine 83:E3CB Kind5DRise
 * WHAT IT DOES: The start of the cloud's rise, which kinds $5D, $8B and $8C
 * share (Kind5DRiseFrame goes on with it): sound $28; its height's offset
 * (by Aladdin's lives, Kind5CPathByLives, and twice its $07); its $21, $07,
 * its landed, count and rise_cleared cleared; speed entry $45. (The original
 * keeps its caller's return address in +$43-$45: read by nothing, not kept
 * here; the actor check does not compare them.)
 */
void Kind5DRiseBegin(Actor *a)
{
    SoundQueueAdd(0x28);
    own(a)->height_at = (uint8_t)(k5d_heights_at(Kind5CPathByLives()) + (a->spawn_byte << 1));
    a->spawn_at = 0;
    a->spawn_byte = 0;
    own(a)->landed = 0;
    own(a)->count = 0;
    own(a)->rise_cleared = 0;
    ActorSpeedYSet(a, 0x45);
}

/* One frame of the rise (the original's code after each BRK): up a step
   (ActorMoveY); until its y is its height's or more, a sparkle (kind $5F,
   its $07 bit 0 flipped each time) every 4 frames. True once it is up: its
   caller's code goes on in that same turn. */
bool Kind5DRiseFrame(Actor *a)
{
    ActorMoveY(a);
    if (pixels(a->y) < k5d_height(own(a)->height_at)) {
        if (--own(a)->count & 0x80) {
            (void)ActorCreateChild8(a, 0x5F);
            own(a)->count = 0x03;
            a->spawn_byte ^= 0x01;
        }
        return false;
    }
    return true;
}

/*
 * @routine 83:E29B Kind5DStart
 * WHAT IT DOES: Actor kind $5D, a cloud: rises (Kind5DRise), then waits
 * for Aladdin to land on it; then marks it for its maker, sinks under him
 * (preset $49) and rises back (preset $4A), and waits for him to leave
 * it; then sinks and rises once more, and waits for him again. Each frame
 * of the waits, Kind5DParentCheck and Kind5DLandTest.
 * Also 83:E3CB Kind5DRise: from where its maker made it, up (speed entry
 * $45) to its height (by Aladdin's lives, Kind5CPathByLives, and twice its
 * $07), with sound $28 and a sparkle (kind $5F, its $07 bit 0 flipped each
 * time) every 4 frames; and 83:E30E Kind5DIdle, where its wait routine
 * sends it for its end.
 */
int Kind5DStart(Actor *a)
{
    switch (a->resume) {
    case ACTOR_START:
        Kind5DRiseBegin(a);
        a->resume = RISE;
        return 1;
    case RISE:
        if (!Kind5DRiseFrame(a))
            return 1;
        a->anim_flags = 0x01;
        a->flags = 0x90;
        own(a)->on = 0;
        own(a)->was_on = 0;
        own(a)->go = 0;
        own(a)->state = 0;
        AnimStart(a, 0);
        a->resume = WAIT_FIRST;
        return 1;
    case WAIT_FIRST:
        if (!changed(a))
            return 1;
        own(a)->landed++;
        own(a)->go = 1;
        return sink(a, SINK_FIRST);
    case WAIT_SECOND:
        if (!changed(a))
            return 1;
        return sink(a, SINK_SECOND);
    case SINK_FIRST:
    case SINK_SECOND:
        if (!step(a, false))
            return 1;
        ActorMotionPreset(a, 0x4A);
        a->resume = a->resume == SINK_FIRST ? BACK_FIRST : BACK_SECOND;
        return 1;
    case BACK_FIRST:
    case BACK_SECOND:
        if (step(a, true))
            return 1;
        a->resume = a->resume == BACK_FIRST ? WAIT_SECOND : WAIT_FIRST;
        return 1;
    default:                            /* IDLE */
        return 1;
    }
}

/*
 * @routine 83:E352 Kind5DWait
 * WHAT IT DOES: Kind $5D's wait routine, a timed sequence: was_on = on and
 * its animation each frame; once go is set, $B0 frames; its +$08 bit 4
 * set, $1F frames, then animation 1 and its code to go on at Kind5DIdle;
 * $38 frames, then it ends for good.
 */
int Kind5DWait(Actor *a)
{
    uint8_t *count = &own(a)->count;

    own(a)->was_on = own(a)->on;
    AnimStep(a);
    switch (own(a)->state) {
    case 0:
        if (own(a)->go) {
            *count = 0xB0;
            own(a)->state++;
        }
        return ACTOR_GOES_ON;
    case 1:
        if (!--*count)
            own(a)->state++;
        return ACTOR_GOES_ON;
    case 2:
        a->anim_flags |= 0x10;
        *count = 0x1F;
        own(a)->state++;
        return ACTOR_GOES_ON;
    case 3:
        if (--*count)
            return ACTOR_GOES_ON;
        AnimStart(a, 1);
        *count = 0x38;
        a->resume = IDLE;
        own(a)->state++;
        return ACTOR_GOES_ON;
    default:                            /* 4 (none past it is set) */
        if (--*count)
            return ACTOR_GOES_ON;
        return ActorEndPlaced(a);
    }
}
