/*
 * guard_escort.c: the escort's moves, kind $08's records started with $07
 * 7 to 10 (and the record kind $69 sends to a restart): it waits at a spot
 * until Aladdin comes near, then follows him on foot, falling off ledges
 * and landing again; sent back to its restart point once he is far to its
 * left.
 */
#include "actor/guard.h"
#include "actor/kinds_d.h"
#include "video/view.h"

#define FAR_LEFT 0x00C0         /* how far left of the actor the player must be */

/* Its restart point `at`, a resume point of its code, for ActorRestart... */
static void restart_at(Actor *a, uint8_t at) { a->own.guard.restart_at = at; }

/*
 * @routine A5:EF83 ActorRestartIfPlayerFarLeft
 * WHAT IT DOES: True when the player is more than 192 pixels left of the
 * actor: its code then goes back to its restart point. The original adds
 * the carry it is entered with: walking on the ground the previous frame's
 * ActorSnapToGround has left it set, so then it is more than 193 pixels
 * (measured on p4-2: the escort at 514 with him at 321 is not sent back, at
 * 517 it is).
 */
static bool far_left_by(const Actor *a, unsigned carry)
{
    return view_add(pixels(g.actors[0].x), FAR_LEFT + carry) < view_pos(pixels(a->x));
}

static bool far_left(const Actor *a)
{
    return far_left_by(a, 0);
}

/* A frame of the follow: back to its restart point (run at once) when he
   is far to its left. Returns true when it restarted; `*r` its turn's wait. */
static bool restarted(Actor *a, int *r, unsigned carry)
{
    if (!far_left_by(a, carry))
        return false;
    a->resume = a->own.guard.restart_at;
    *r = GuardEscort(a);
    return true;
}

/*
 * @routine A5:EF3F EscortFollow
 * WHAT IT DOES: The escort waits until Aladdin is near (ActorNearPlayerX
 * 8), then follows him on foot (speed entry $12, animation 2), falling off
 * ledges (preset $7E) and landing again; whenever he is more than 192
 * pixels to its left it goes back to its restart point.
 */
static int follow(Actor *a, uint8_t restart)
{
    restart_at(a, restart);
    a->resume = G_ESCORT_FOLLOW;
    return 1;
}

/* At spot `spot`, flipped, in its first pose; then the follow, restarting
   at `restart`. */
static int wait_spot(Actor *a, uint8_t spot, uint8_t restart)
{
    a->flip = 1;
    AnimStart(a, 0);
    ActorPlaceAtSpot(a, spot);
    return follow(a, restart);
}

/* On foot: speed entry $12, animation 2. */
static int walk(Actor *a)
{
    ActorSpeedXFromA5(a, 0x12);
    ActorAnimChange(a, 0x02);
    a->resume = G_ESCORT_WALK;
    return 1;
}

/*
 * @routine A5:EF0C EscortStaySpot18
 * WHAT IT DOES: The escort stands at spot $18 for good.
 * Also A5:EF15 EscortWaitSpot0 (flipped, at spot 0, then the follow,
 * restarting at EscortWaitSpot4), A5:EF2B EscortWaitSpot4 (spot 4;
 * restarting at EscortStaySpot18), A5:EF97 EscortWaitSpot0C (spot $0C;
 * restarting at EscortStaySpot18), A5:EFAE EscortWaitSpot10 (spot $10;
 * restarting at its wait at spot $14, A5:EFC5: until Aladdin is near it
 * there, then on into A5:EFDE EscortFlyStart: faced the other way (flip 0),
 * animation 2, thrown off by the motion preset $7E, and each frame
 * (A5:EFEE) it flies (rise and fall animation, ActorFly) until Aladdin is
 * more than 192 pixels to its left, when it stays at spot $18 for good;
 * landing in the ground or leaving it, the preset again. The decomp
 * record's note that no script reaches A5:EFDE is wrong: p4-2 (level 13,
 * the escort at x 2304) runs it by falling through from the near test.
 */
int GuardEscort(Actor *a)
{
    int r;

    switch (a->resume) {
    case G_ESCORT_STAY18:
        ActorPlaceAtSpot(a, 0x18);
        a->resume = G_ESCORT_STAYING;
        return 1;
    case G_ESCORT_SPOT0:
        return wait_spot(a, 0x00, G_ESCORT_SPOT4);
    case G_ESCORT_SPOT4:
        return wait_spot(a, 0x04, G_ESCORT_STAY18);
    case G_ESCORT_SPOT0C:
        return wait_spot(a, 0x0C, G_ESCORT_STAY18);
    case G_ESCORT_SPOT10:
        return wait_spot(a, 0x10, G_ESCORT_SPOT10_AGAIN);
    case G_ESCORT_SPOT10_AGAIN:
        a->flip = 1;
        AnimStart(a, 0);
        ActorPlaceAtSpot(a, 0x14);
        a->resume = G_ESCORT_SPOT10_NEAR;
        return 1;
    case G_ESCORT_SPOT10_NEAR:
        if (!ActorNearPlayerX(a, 0x08))
            return 1;
        a->flip = 0;
        AnimStart(a, 0x02);
        ActorMotionPreset(a, 0x7E);
        a->resume = G_ESCORT_FLY;
        return 1;
    case G_ESCORT_FLY:
        if (far_left(a)) {
            ActorPlaceAtSpot(a, 0x18);
            a->resume = G_ESCORT_STAYING;
            return 1;
        }
        ActorAnimRiseFall(a);
        ActorFly(a);
        if (ActorOutOfGround(a))
            ActorMotionPreset(a, 0x7E);
        return 1;
    case G_ESCORT_FOLLOW:
        if (!ActorNearPlayerX(a, 0x08))
            return 1;
        a->flip = 0;
        return walk(a);
    case G_ESCORT_WALK:
        if (restarted(a, &r, 1))     /* on the ground: the carry ActorSnapToGround left */
            return r;
        ActorMoveX(a);
        if (ActorSnapToGround(a, NULL))
            return 1;
        ActorMotionPreset(a, 0x7E);
        a->resume = G_ESCORT_FALL;
        return 1;
    case G_ESCORT_FALL:
        if (restarted(a, &r, 0))
            return r;
        ActorAnimRiseFall(a);
        ActorFly(a);
        if (!ActorOutOfGround(a))
            return 1;
        return walk(a);
    default:                            /* G_ESCORT_STAYING */
        return 1;
    }
}
