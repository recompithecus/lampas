/*
 * guard.h: what the files of actor kind $08, the guard (guard_start.c,
 * guard_pieces.c, guard_chase.c, guard_states.c), share and nothing else
 * reads: its own bytes, its resume points and its code words.
 */
#ifndef ALADDIN_GUARD_H
#define ALADDIN_GUARD_H

#include "actor/actor_own.h"
#include "map/map.h"

/* its own bytes are a->own.guard (GuardOwn, kind_own.h) */

/* its resume points: the entries its code words name (the original's
   writes of its resume address, $03) and the places inside its moves */
enum {
    G_WALK_IN = ACTOR_RESUME_OWN,   /* its start's 40-frame walk */
    G_STOP,                     /* A5:E5B6 GuardStop's entry (its code word): it yields first */
    G_STOP_FRAME,               /* each frame of it */
    G_RUN,                      /* A5:E5E8 GuardRun's entry */
    G_RUN_ON,                   /* each frame of the run */
    G_RUN_EDGE,                 /* off an edge: after its first frame in the air */
    G_RUN_DOWN_SPAWN,           /* GuardRunDown: its children thrown */
    G_RUN_DOWN_WAIT,            /* waiting for their report */
    G_JUMP,                     /* A5:E6A0 GuardJump's entry */
    G_JUMP_AIR,                 /* each frame in the air */
    G_SETTLE,                   /* landed: each frame of its settle */
    G_CLIMB,                    /* each frame up a wall */
    G_GIVE_UP,                  /* A5:E794 GuardGiveUp's entry */
    G_GIVE_UP_HIDDEN,           /* while something holds it back */
    G_GIVE_UP_BACK,             /* put at Aladdin: until it can be hit again */
    G_LAND_WAIT,                /* GuardLand: after 32 frames of pose 7 */
    G_WALK,                     /* A5:E807 GuardWalk's entry */
    G_STILL,                    /* for good */
    G_CHASE_POSE,               /* A5:E812 GuardChasePose's entry */
    G_CHASE_POSE_ON,            /* after 96 frames of pose $14 */
    G_NOT_CONVERTED,            /* a start its $07 names that is other code (reported) */
    G_RESTART,                  /* A5:E554 GuardRestart: its fields cleared, on by its $07 (kind $69 sends the escort here) */

    /* the escort's moves (guard_escort.c): from G_ESCORT_FIRST */
    G_ESCORT_STAY18,            /* A5:EF0C EscortStaySpot18's entry */
    G_ESCORT_STAYING,           /* for good */
    G_ESCORT_SPOT0,             /* A5:EF15 EscortWaitSpot0's entry */
    G_ESCORT_SPOT4,             /* A5:EF2B EscortWaitSpot4's */
    G_ESCORT_SPOT0C,            /* A5:EF97 EscortWaitSpot0C's */
    G_ESCORT_SPOT10,            /* A5:EFAE EscortWaitSpot10's */
    G_ESCORT_SPOT10_AGAIN,      /* A5:EFC5: its restart point, at spot $14 */
    G_ESCORT_SPOT10_NEAR,       /* each frame until Aladdin is near it there */
    G_ESCORT_FOLLOW,            /* A5:EF3F EscortFollow: each frame until Aladdin is near */
    G_ESCORT_WALK,              /* each frame of its walk after him */
    G_ESCORT_FALL,              /* each frame of its fall off a ledge */
    G_ESCORT_FLY                /* A5:EFEE, each frame of the flight A5:EFDE EscortFlyStart starts (Aladdin near its spot $14 wait) */
};
#define G_ESCORT_FIRST G_ESCORT_STAY18

/* the scripted figures' ways ($07 1-6; guard_scene.c): from G_SCENE_FIRST */
enum {
    G_SCENE_RUNS = G_ESCORT_FLY + 1,   /* A5:EB31 PlayerSceneRuns's entry */
    G_SR_BEGIN, G_SR_RUN, G_SR_DROP, G_SR_PLAYER, G_SR_BACK, G_SR_BACK_RUN, G_SR_REAR, G_SR_JUMP, G_SR_PASS,
    G_SR_LEAP, G_SR_END,
    G_SCENE_FALLPOSE,           /* A5:EEE1 PlayerSceneFallPose */
    G_FP_FALL, G_FP_POSE, G_FP_HOLD, G_FP_END,
    G_SCENE_LEAP,               /* A5:EC45 PlayerSceneLeap */
    G_LP_BEGIN, G_LP_RUN, G_LP_AIR, G_LP_POSE, G_LP_STAY,
    G_SCENE_HOPS,               /* A5:EC9D PlayerSceneHops */
    G_HP_FALL, G_HP_RUN, G_HP_STAND, G_HP_POSE, G_HP_JUMP,
    G_SCENE_WALKOFF,            /* A5:EE29 PlayerSceneWalkOff */
    G_WO_FALL, G_WO_MARK, G_WO_POSE1, G_WO_POSE2, G_WO_PLAYER, G_WO_TURN, G_WO_CUE, G_WO_AFTER, G_WO_FOREVER,
    G_SCENE_DROPIN,             /* A5:ED0F PlayerSceneDropIn */
    G_DI_FALL, G_DI_SPOT, G_DI_LEAP, G_DI_POSE_ENTRY, G_DI_POSE, G_DI_HURT, G_DI_LEAP2, G_DI_FALL2, G_DI_P1,
    G_DI_WAIT07, G_DI_WALK, G_DI_WAIT_BE, G_DI_P2, G_DI_WALK2, G_DI_FOREVER,
    G_SCENE_START,              /* A5:E826 GuardSceneStart: where kind $92 sends the escort; by its +$47 */
    G_SC_MOVE, G_SC_FLY, G_SC_AGAINST, G_SC_AGAINST_WAIT,   /* A5:E96C GuardSceneCharge's loops */
    G_SW_AHEAD1, G_SW_DROP1, G_SW_WALK1, G_SW_FALL1, G_SW_FALL2, G_SW_FALL3, G_SW_FALL4,    /* A5:E835 GuardSceneWalkOut's loops */
    G_SW_AHEAD2, G_SW_DROP2, G_SW_WALK2, G_SW_FALL5
};
#define G_SCENE_FIRST G_SCENE_RUNS

int Kind08Start(Actor *a);              /* guard_start.c: 83:9205 Kind08Enter, A5:E515 GuardStart, A5:E554 GuardRestart */
int GuardPieces(Actor *a);              /* guard_pieces.c: every resume point from G_WALK_IN */
int GuardScene(Actor *a);               /* guard_scene.c: the scripted figures' ways, from G_SCENE_FIRST */
int GuardEscort(Actor *a);              /* guard_escort.c: the escort's moves, from G_ESCORT_FIRST */
int guard_stop(Actor *a);               /* on at GuardStop */
void guard_chase(Actor *a);             /* guard_chase.c: A5:F0F4 GuardChase */
void guard_chase_speed_up(Actor *a);    /* A5:F127 GuardChaseSpeedUp */
void guard_chase_close(Actor *a);       /* A5:F172 GuardChaseClose */

#endif
