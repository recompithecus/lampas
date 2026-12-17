/*
 * kind_own.h: Actor.own, the bytes of an actor's record that its kind keeps
 * for itself, as each kind (or family of kinds sharing routines, or shared
 * routine) names them.
 *
 * The original's record kept them at +$0A, $11, $13, $16-$18, $29-$2A,
 * $35-$36, $3A-$49, $4C-$4F and $4A-$4B. own keeps the same 32 bytes in that
 * order (+$4A-$4B last: a kind that keeps no byte stream in Actor.stream uses
 * them for its own), so a value is where the original kept it and the state
 * comparison (tools/state_fields.csv) lines the bytes up the same way. Every
 * view below lays its fields over those places; OWN_AT asserts each field's
 * place against the original's offset. A value the original kept in bytes
 * that are not together, or not at an even place, is a packed field or bytes
 * with accessors named by meaning.
 *
 * +$16-$18 and +$29-$2A here are the own bytes of the kinds that keep their
 * own values there; a kind whose +$16 is a probe list uses Actor.probes, one
 * whose +$29 is its picture list Actor.own_pictures, and the byte stream is
 * Actor.stream: separate fields, never these bytes.
 */
#ifndef ALADDIN_KIND_OWN_H
#define ALADDIN_KIND_OWN_H

#include <stddef.h>
#include <stdint.h>

/* where the record's byte +$off is kept in own (the order above) */
#define OWN_PLACE(off) ((off) == 0x0A ? 0 : (off) == 0x11 ? 1 : (off) == 0x13 ? 2 : (off) <= 0x18 ? (off) - 0x13 : \
                        (off) <= 0x2A ? (off) - 0x23 : (off) <= 0x36 ? (off) - 0x2D : (off) <= 0x49 ? (off) - 0x30 : \
                        (off) <= 0x4B ? (off) - 0x2C : (off) - 0x32)
/* a view's field is the record's byte +$off */
#define OWN_AT(type, field, off) _Static_assert(offsetof(type, field) == OWN_PLACE(off), #type "." #field " is the record's " #off)

/* ---- the first 16 (+$0A to +$3F): what the shared routines keep there for
   every kind; a kind that keeps its own values in them spells them out ---- */

typedef struct OwnHead {
    uint8_t unread;             /* +$0A: $40 for Aladdin (his starts), 0 when the record is cleared (ActorClearFields); read by nothing found */
    uint8_t health;             /* +$11: the hits it takes before it is beaten (a stomp takes one: player_touch.c); a shot's: bit 7 set, harmless (shot_hit.c) */
    uint8_t phase;              /* +$13: 0 when the record is cleared (ActorClearFields); the kinds that keep a phase here name it in their views */
    uint8_t unused16[3];        /* +$16-$18 */
    uint8_t unused29[2];        /* +$29-$2A */
    uint16_t stomped_at;        /* +$35-$36: where ActorStompedByPlayer keeps its resume point (a->resume) */
    uint8_t unused3a[6];        /* +$3A-$3F */
} OwnHead;

OWN_AT(OwnHead, health, 0x11);
OWN_AT(OwnHead, phase, 0x13);
OWN_AT(OwnHead, stomped_at, 0x35);
_Static_assert(sizeof(OwnHead) == 16, "the head is +$0A to +$3F");

/* ---- the shared routines' views: a routine that serves many kinds reads
   their bytes through its own view; a kind's code that sets them up for it
   writes them through the same view, and the kind's own view leaves those
   places to it (or embeds the routine's part, where it is one piece) ---- */

/* ActorBobY's byte (motion.c) */
typedef struct BobOwn {
    OwnHead head;
    uint8_t unused40[9];        /* +$40-$48 */
    uint8_t rising;             /* +$49: which way the bob goes (0 down) */
} BobOwn;

OWN_AT(BobOwn, rising, 0x49);

/* ActorKnockedAway's count (knocked_away.c; kinds $20, $2D, $57, $63) */
typedef struct KnockedOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of its pose before it flies off */
} KnockedOwn;

OWN_AT(KnockedOwn, frames, 0x40);

/* ActorFlagOnce's flag and its drops (actor_steps.c, flag_drops.c,
   children_start.c; kinds $4D, $4F) */
typedef struct FlagOwn {
    OwnHead head;
    uint8_t drops;              /* +$40: FlagDropThree: the children still to drop, counted down past 0 */
    uint8_t mask;               /* +$41: its flag's bit in g.level_flags (and g.opened_flags: ActorVariantChildStep) */
} FlagOwn;

OWN_AT(FlagOwn, drops, 0x40);
OWN_AT(FlagOwn, mask, 0x41);

/* ActorSpawnRing's count and place in its table (spawn_group.c; kind $4F) */
typedef struct RingOwn {
    OwnHead head;
    uint8_t left;               /* +$40: the children still to spawn (0 when all five were) */
    uint8_t unused41[2];        /* +$41-$42 */
    uint8_t at;                 /* +$43: the ring table's entry last used, a byte offset (4 an entry) */
} RingOwn;

OWN_AT(RingOwn, left, 0x40);
OWN_AT(RingOwn, at, 0x43);

/* a keeper's children, which ActorEndFarWithChildren ends with it
   (actor_range.c; kind $3D's keeper) */
typedef struct KeeperOwn {
    OwnHead head;
    struct {
        uint8_t index;          /* +$40, +$42: the child's record, its index in g.actors */
        uint8_t unused;         /* +$41, +$43 */
    } child[2];
    uint8_t count;              /* +$44: how many (1 or 2) */
} KeeperOwn;

OWN_AT(KeeperOwn, child, 0x40);
OWN_AT(KeeperOwn, child[1].index, 0x42);
OWN_AT(KeeperOwn, count, 0x44);

/* the animation frame ActorYByFrame47 and ActorYByFrame keep, to move the
   actor when it changes (actor_y_steps.c, kind $38; actor_steps.c, kind $6D) */
typedef struct FrameKeptOwn {
    OwnHead head;
    uint8_t unused40[7];        /* +$40-$46 */
    uint8_t frame47;            /* +$47: ActorYByFrame47's */
    uint8_t unused48;           /* +$48 */
    uint8_t frame;              /* +$49: ActorYByFrame's */
} FrameKeptOwn;

OWN_AT(FrameKeptOwn, frame47, 0x47);
OWN_AT(FrameKeptOwn, frame, 0x49);

/* the place ActorKeepSpot keeps (actor_moves.c), that PlayerMoveWithActor
   moves Aladdin by (player/attach.c): pixels, +$4C-$4F; the kinds that keep
   it (kinds $3D, $5D, $68, $7D) embed it there */
typedef struct KeptSpot {
    uint16_t x;                 /* +$4C-$4D */
    uint16_t y;                 /* +$4E-$4F */
} KeptSpot;

typedef struct SpotOwn {
    OwnHead head;
    uint8_t unused40[10];       /* +$40-$49 */
    KeptSpot kept;              /* +$4C-$4F */
} SpotOwn;

OWN_AT(SpotOwn, kept, 0x4C);

/* the point moves' bytes (point_moves.c; kinds $31, $3E, $41, $43, $57) */
typedef struct PointMoveOwn {
    OwnHead head;
    uint8_t unused40[5];        /* +$40-$44 */
    uint16_t rise_limit __attribute__((packed));    /* +$45-$46: ActorRiseWhenInReach's top speed down */
    uint8_t unused47;           /* +$47 */
    uint16_t goto_x;            /* +$48-$49: ActorGoToPoint's point, pixels */
    uint8_t goto_set;           /* +$4C: its direction set (ActorMoveByVector's) */
    uint8_t spawn_kind;         /* +$4D: ActorSpawnLookWait's kind */
    uint8_t unused4e[2];        /* +$4E-$4F */
    uint16_t goto_y;            /* +$4A-$4B */
} PointMoveOwn;

OWN_AT(PointMoveOwn, rise_limit, 0x45);
OWN_AT(PointMoveOwn, goto_x, 0x48);
OWN_AT(PointMoveOwn, goto_set, 0x4C);
OWN_AT(PointMoveOwn, spawn_kind, 0x4D);
OWN_AT(PointMoveOwn, goto_y, 0x4A);

/* an actor that carries Aladdin or lifts him (player_carry.c; kinds $31,
   $3B, $3F, $43, $49, $58, $5B) */
typedef struct CarryOwn {
    OwnHead head;
    uint8_t unused40[3];        /* +$40-$42 */
    uint8_t rides;              /* +$43: 1 when he rides it this frame (ActorTestCarries) */
    int8_t lift;                /* +$44: ActorLiftPlayerStep's step: 0 waiting for him, negative counting up to it, positive holding him */
    uint8_t unused45[3];        /* +$45-$47 */
    uint16_t kept_x;            /* +$48-$49: its place as ActorTestCarries kept it, pixels */
    uint8_t box;                /* +$4C: the box ActorTestCarries tests him by */
    uint8_t unused4d[3];        /* +$4D-$4F */
    uint16_t kept_y;            /* +$4A-$4B */
} CarryOwn;

OWN_AT(CarryOwn, rides, 0x43);
OWN_AT(CarryOwn, lift, 0x44);
OWN_AT(CarryOwn, kept_x, 0x48);
OWN_AT(CarryOwn, box, 0x4C);
OWN_AT(CarryOwn, kept_y, 0x4A);

/* an actor that takes hold of Aladdin (player_grab.c, ActorHoldPlayer;
   kinds $33, $77, $86, $A0): its +$13 is its own */
typedef struct HoldOwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t held_at;            /* +$13: the offset he is held at above it (PlayerSpotAboveActor's) */
    uint8_t unused16[13];       /* +$16-$3F */
    uint8_t unused40[13];       /* +$40-$4E */
    uint8_t pause;              /* +$4F: frames after it let him go before it can hold him again */
} HoldOwn;

OWN_AT(HoldOwn, held_at, 0x13);
OWN_AT(HoldOwn, pause, 0x4F);

/* a shot Aladdin throws (thrown_shot.c; kinds $10, $14-$17) */
typedef struct ShotOwn {
    OwnHead head;               /* head.health: 0, it hits (shot_hit.c) */
    uint8_t launch;             /* +$40: frames before bit 7 of its anim_flags (not yet hitting) is cleared */
} ShotOwn;

OWN_AT(ShotOwn, launch, 0x40);

/* the story's figures (kinds $36, $95, $96): their counts */
typedef struct FigureOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of its walk or step */
    uint8_t step;               /* +$41: kind $95: part 8's step; the hops left */
    uint8_t unused42[8];        /* +$42-$49 */
    uint8_t hop;                /* +$4C: kind $95: the hops' set, then its offset (set * 2) */
} FigureOwn;

OWN_AT(FigureOwn, step, 0x41);
OWN_AT(FigureOwn, hop, 0x4C);

/* ---- Aladdin (the player's record) ---- */

/* his own bytes on foot (player/player_own.h's users) */
typedef struct PlayerOwn {
    OwnHead head;               /* head.unread: $40 from his starts */
    uint8_t pose_frames;        /* +$40: frames left of a pose; the jump's pose step */
    uint8_t pose_timer;         /* +$41: frames left of a timed pose step (in the ending's ride, the flag kind $72 takes its look from) */
    uint16_t top_y;             /* +$42-$43: his y pixels as the jump's rise ended */
    uint8_t unused44[3];        /* +$44-$46 */
    uint8_t land_frames;        /* +$47: frames left of a landing's pose */
    uint8_t unused48[6];        /* +$48-$49, +$4C-$4F */
    uint8_t wait_frames;        /* +$4A: frames left of the walk in or the standing throw (or the carpet's) */
} PlayerOwn;

OWN_AT(PlayerOwn, pose_frames, 0x40);
OWN_AT(PlayerOwn, pose_timer, 0x41);
OWN_AT(PlayerOwn, top_y, 0x42);
OWN_AT(PlayerOwn, land_frames, 0x47);
OWN_AT(PlayerOwn, wait_frames, 0x4A);

/* his own bytes on the carpet (player/carpet.c, and the ending's ride in
   player/scene.c); its wait is PlayerOwn's wait_frames, its bob own.bob */
typedef struct CarpetOwn {
    OwnHead head;
    uint8_t unused40;           /* +$40 */
    uint8_t diving;             /* +$41: nonzero, tilted to dive (move 3) */
    uint8_t climbing;           /* +$42: nonzero, tilted to climb (move 1) */
    uint8_t tilted;             /* +$43: CarpetTilt's answer */
    uint8_t sped_up;            /* +$44: nonzero, it has sped up to cruise (direction 9) */
    uint8_t slowed;             /* +$45: nonzero, it has slowed to cruise (direction 8) */
    uint16_t stretch_frames;    /* +$46-$47: the ending's ride: frames left of a stretch of it */
} CarpetOwn;

OWN_AT(CarpetOwn, diving, 0x41);
OWN_AT(CarpetOwn, climbing, 0x42);
OWN_AT(CarpetOwn, tilted, 0x43);
OWN_AT(CarpetOwn, sped_up, 0x44);
OWN_AT(CarpetOwn, slowed, 0x45);
OWN_AT(CarpetOwn, stretch_frames, 0x46);

/* the mark under his feet (player/ground_mark.c) */
typedef struct GroundMarkOwn {
    OwnHead head;
    uint8_t anim_wanted;        /* +$40: the animation it is to show */
    uint8_t anim;               /* +$41: the animation it shows */
} GroundMarkOwn;

OWN_AT(GroundMarkOwn, anim_wanted, 0x40);
OWN_AT(GroundMarkOwn, anim, 0x41);

/* ---- the guard, kind $08 (actor/guard*.c), and the escort's markers ---- */

typedef struct GuardOwn {
    OwnHead head;
    uint8_t cleared;            /* +$40: cleared at its start (read by nothing found) */
    uint8_t moving;             /* +$41: counted up while a move (or a scene) is under way, cleared when it ends; nonzero, it does not chase */
    uint8_t frames;             /* +$42: frames left of a walk or a settle; a scene's frames left of a run or a walk */
    uint8_t unused43;           /* +$43 */
    uint8_t in_air;             /* +$44: set for the frame it leaves the ground; nonzero, it may jump down to Aladdin */
    uint8_t gone;               /* +$45: counted up when it runs off for good */
    uint8_t back_off;           /* +$46: nonzero, a wall it cannot climb turns it back */
    uint8_t scene;              /* +$47: the escort's scene, the $07 of the kind $92 marker that sent it (GuardSceneStart's table) */
    uint8_t unused48;           /* +$48 */
    union {
        uint8_t shown;          /* +$49: nonzero (started by $07 12), it never gives up the chase */
        uint8_t leaps;          /* +$49, the running figure of a scene: counted up as it rears to leap */
    };
    uint8_t unused4c;           /* +$4C */
    uint8_t state;              /* +$4D: its wait routine's state */
    uint8_t restart_at;         /* +$4E: the escort's restart point, a resume point of its code (the original's code word) */
} GuardOwn;

OWN_AT(GuardOwn, cleared, 0x40);
OWN_AT(GuardOwn, moving, 0x41);
OWN_AT(GuardOwn, frames, 0x42);
OWN_AT(GuardOwn, in_air, 0x44);
OWN_AT(GuardOwn, gone, 0x45);
OWN_AT(GuardOwn, back_off, 0x46);
OWN_AT(GuardOwn, scene, 0x47);
OWN_AT(GuardOwn, shown, 0x49);
OWN_AT(GuardOwn, leaps, 0x49);
OWN_AT(GuardOwn, state, 0x4D);
OWN_AT(GuardOwn, restart_at, 0x4E);

/* ActorCircleWipeStep's radius (video/circle_wipe.c; kind $69) */
typedef struct CircleWipeOwn {
    OwnHead head;
    uint8_t unused40[5];        /* +$40-$44 */
    uint8_t radius;             /* +$45: the wipe's radius, a pixel more each step */
} CircleWipeOwn;

OWN_AT(CircleWipeOwn, radius, 0x45);

/* kind $69, which wipes the screen to the escort and hands it its place
   (its wipe's radius is own.wipe's) */
typedef struct Kind69Own {
    OwnHead head;
    uint8_t steps;              /* +$40: steps of the wipe left; frames of a ride */
    uint8_t unused41;           /* +$41 */
    uint8_t handed;             /* +$42: set once the escort has its place (the wait routine: it rides the escort) */
} Kind69Own;

OWN_AT(Kind69Own, steps, 0x40);
OWN_AT(Kind69Own, handed, 0x42);

/* ---- the figures of the scenes and the story ---- */

/* kinds $11 and $13, which play one animation a few frames (actor/kind_brief.c) */
typedef struct BriefOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left */
} BriefOwn;

OWN_AT(BriefOwn, frames, 0x40);

/* kind $72, which rides along at Aladdin's place (game/scene_figures.c) */
typedef struct Kind72Own {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t phase;              /* +$13: (OwnHead's) */
    uint16_t probe_word __attribute__((packed));    /* +$16-$17: the word $D6B5 its start writes (no routine reads it as a probe list) */
    uint8_t unused18;           /* +$18 */
    uint8_t unused29[2];        /* +$29-$2A */
    uint16_t stomped_at;        /* +$35-$36: (OwnHead's) */
    uint8_t unused3a[14];       /* +$3A-$47 */
    uint8_t along_move;         /* +$48: the player's move it last took up */
} Kind72Own;

OWN_AT(Kind72Own, probe_word, 0x16);
OWN_AT(Kind72Own, stomped_at, 0x35);
OWN_AT(Kind72Own, along_move, 0x48);

/* kind $9B, a figure of the story's scenes (actor/story_actor_9b.c) */
typedef struct Kind9BOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a step */
    uint8_t unused41;           /* +$41 */
    uint8_t bobbing;            /* +$42: nonzero, its wait bobs it (ActorBob) */
    uint8_t unused43;           /* +$43 */
    int8_t bob_count;           /* +$44: ActorBob's count: 0 still, negative going up, positive going down */
} Kind9BOwn;

OWN_AT(Kind9BOwn, frames, 0x40);
OWN_AT(Kind9BOwn, bobbing, 0x42);
OWN_AT(Kind9BOwn, bob_count, 0x44);

/* kind $26, the continue screen's places and its watcher (game/continue_choice.c) */
typedef struct ContinueChoiceOwn {
    OwnHead head;
    uint8_t sink;               /* +$40: frames left of its sinking */
    uint8_t unused41;           /* +$41 */
    uint8_t watcher;            /* +$42: set: it is the watcher */
    uint8_t unused43;           /* +$43 */
    uint8_t taken;              /* +$44: set once Aladdin has stepped into it */
    uint8_t anim;               /* +$45: the animation it shows */
    uint8_t pad;                /* +$46: the pad's directions, copied each frame */
} ContinueChoiceOwn;

OWN_AT(ContinueChoiceOwn, sink, 0x40);
OWN_AT(ContinueChoiceOwn, watcher, 0x42);
OWN_AT(ContinueChoiceOwn, taken, 0x44);
OWN_AT(ContinueChoiceOwn, anim, 0x45);
OWN_AT(ContinueChoiceOwn, pad, 0x46);

/* ---- the nine-piece chain: its head (kind $73) and its pieces (kinds $74
   and $75): chain_start.c, chain_piece.c, chain_followers.c, kind73.c,
   and the routines only the chain uses (kind_steps.c's path steps,
   actor_setup.c's ActorStartBy40, anim_pick.c's ActorAnimBy40) ---- */

/* the path a piece follows: ActorStreamStart sets it up from a byte
   stream (Actor.stream), ActorPathNext steps it */
typedef struct ChainPath {
    uint8_t first;              /* +$45: frames each step of a new run is taken for */
    uint8_t each;               /* +$46: frames each step is taken for */
    uint8_t frames;             /* +$47: frames left of this step; 0: stopped */
    uint16_t step __attribute__((packed));  /* +$48-$49: added to its place along the path each frame */
    uint8_t streams;            /* +$4C: counted up by each stream start; nonzero, it follows the path (ActorPathStep) */
    uint8_t steps;              /* +$4D: steps left of this run */
} ChainPath;

typedef struct ChainOwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    int8_t health;              /* +$11: the head's health: 7 at its start; negative, beaten */
    uint8_t phase;              /* +$13: (OwnHead's) */
    uint16_t slide_row __attribute__((packed));     /* +$16-$17: a slide's row (0, 2, 4 or 6), which picks its targets and steps */
    uint8_t start_cleared;      /* +$18: cleared by ActorStartBy40 and read by nothing (the list's test is Actor.list_done, a separate byte) */
    uint8_t unused29[2];        /* +$29-$2A */
    uint16_t stomped_at;        /* +$35-$36: the resume point kept while it is struck or gone (ChainPieceEnd goes back to it): set by the
                                   list starts, by ActorStompedByPlayer, and to KIND73_OWN_TURN for the head's own turn */
    uint8_t sweep_speed;        /* +$3A: the eighth piece's sweep speed entry (the original's +$1D); bit 7 set: still */
    uint8_t unused3b[5];        /* +$3B-$3F */
    uint8_t number;             /* +$40: its place in the chain (8: the eighth, which runs the pattern); ActorStartBy40's and ActorAnimBy40's index */
    uint8_t follow_step;        /* +$41: ActorStartBy40's byte: added to g.chain_step, its step as it follows the one before it */
    uint16_t along;             /* +$42-$43: its place along its path, its slide's value; as a follower, its direction (9 bits) */
    uint8_t wait;               /* +$44: frames left before it goes on (the list start's step apart); the eighth's sweep frames */
    ChainPath path;             /* +$45-$4D */
    uint16_t next_made;         /* +$4E-$4F: the piece kind $81's ChildChainAdd made after it, its index in g.actors (read by nothing found) */
} ChainOwn;

OWN_AT(ChainOwn, health, 0x11);
OWN_AT(ChainOwn, phase, 0x13);
OWN_AT(ChainOwn, slide_row, 0x16);
OWN_AT(ChainOwn, start_cleared, 0x18);
OWN_AT(ChainOwn, stomped_at, 0x35);
OWN_AT(ChainOwn, sweep_speed, 0x3A);
OWN_AT(ChainOwn, number, 0x40);
OWN_AT(ChainOwn, follow_step, 0x41);
OWN_AT(ChainOwn, along, 0x42);
OWN_AT(ChainOwn, wait, 0x44);
OWN_AT(ChainOwn, path.first, 0x45);
OWN_AT(ChainOwn, path.each, 0x46);
OWN_AT(ChainOwn, path.frames, 0x47);
OWN_AT(ChainOwn, path.step, 0x48);
OWN_AT(ChainOwn, path.streams, 0x4C);
OWN_AT(ChainOwn, path.steps, 0x4D);
OWN_AT(ChainOwn, next_made, 0x4E);

/* ---- kind $A2: a throw kind $63 sends out (kind_a2.c, actor_84_misc.c's
   ActorAnimFreeFar, its wait) ---- */

typedef struct KindA2Own {
    OwnHead head;
    uint8_t time;               /* +$40: frames left of its way out */
    uint8_t unused41[9];        /* +$41-$49 */
    uint16_t sender;            /* +$4C-$4D: its sender's record, its index in g.actors (ActorSpawnA2; the original's word there is the
                                   record's address); ActorAnimFreeFar reads only its low byte */
} KindA2Own;

OWN_AT(KindA2Own, time, 0x40);
OWN_AT(KindA2Own, sender, 0x4C);

/* ---- kind $88: a thing that flies up a course and back down (kind88.c) ---- */

typedef struct Kind88Own {
    OwnHead head;
    uint16_t floor;             /* +$40-$41: the y pixels it rests at */
    uint8_t course;             /* +$42: the course it was sent on */
} Kind88Own;

OWN_AT(Kind88Own, floor, 0x40);
OWN_AT(Kind88Own, course, 0x42);

/* ---- level 5's carpet course and its clouds: kinds $47, $87, $8B, $8C ---- */

/* kind $47, the platforms of level 5's carpet course (course_platform.c):
   its own values at +$13, +$16-$17 and +$35-$36 too. Its dip is 24 bits
   the original kept at +$4A-$4C, which own keeps apart (+$4C before
   +$4D-$4F, +$4A-$4B last): dip_low and dip_high, read and written whole
   through course_platform.c's dip() and dip_set(); its height without the
   dip, 24 bits at +$4D-$4F, is three bytes at an odd place (base_y(),
   base_y_set()). */
typedef struct CourseOwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t dip_phase;          /* +$13: what its dip is doing: an entry of the dip's phases */
    uint8_t jumped;             /* +$16: counted up when it was moved along the course this frame */
    uint8_t dip_sound;          /* +$17: the dip's sound */
    uint8_t unused18[3];        /* +$18, +$29-$2A */
    uint16_t rider_x;           /* +$35-$36: the player's x pixels as the rider check found them */
    uint8_t unused3a[6];        /* +$3A-$3F */
    uint8_t direction;          /* +$40: the direction it moves along the course: 0 or 1 */
    uint8_t direction_high;     /* +$41: written by nothing here; the rider test reads it as direction's high byte */
    uint8_t flip;               /* +$42: nonzero: its wait routine flips direction (counted up a byte alone) */
    uint8_t flip_high;          /* +$43: written by nothing here; the rider test reads it as flip's high byte */
    uint8_t unused44;           /* +$44 */
    uint16_t moved_x __attribute__((packed));   /* +$45-$46: x pixels moved in the frame */
    uint16_t moved_y __attribute__((packed));   /* +$47-$48: y pixels moved in the frame */
    uint8_t ridden;             /* +$49: nonzero: the player stands on it this frame */
    uint8_t dip_high;           /* +$4C: the dip's top byte (bit 7: risen past its height) */
    uint8_t base_y[3];          /* +$4D-$4F: its y without the dip, 16.8 (low byte first) */
    uint16_t dip_low;           /* +$4A-$4B: the dip's low two bytes */
} CourseOwn;

OWN_AT(CourseOwn, dip_phase, 0x13);
OWN_AT(CourseOwn, jumped, 0x16);
OWN_AT(CourseOwn, dip_sound, 0x17);
OWN_AT(CourseOwn, rider_x, 0x35);
OWN_AT(CourseOwn, direction, 0x40);
OWN_AT(CourseOwn, direction_high, 0x41);
OWN_AT(CourseOwn, flip, 0x42);
OWN_AT(CourseOwn, flip_high, 0x43);
OWN_AT(CourseOwn, moved_x, 0x45);
OWN_AT(CourseOwn, moved_y, 0x47);
OWN_AT(CourseOwn, ridden, 0x49);
OWN_AT(CourseOwn, dip_high, 0x4C);
OWN_AT(CourseOwn, base_y, 0x4D);
OWN_AT(CourseOwn, dip_low, 0x4A);

/* kind $87 (kind87.c): the catcher ($07 0) and its children */
typedef struct Kind87Own {
    OwnHead head;
    uint8_t step;               /* +$40: the shake's steps left */
    uint8_t frames;             /* +$41: frames left of a hold, a blink or a rise; children left to make */
    uint8_t done;               /* +$42: nonzero: no catch (its wait sets it when it stops a shot) */
    uint8_t caught;             /* +$43: counted up as it catches him */
    uint8_t risen;              /* +$44: a child's: nonzero once it rises (then its wait hurts on touch) */
    uint8_t held;               /* +$45: nonzero while it holds him */
} Kind87Own;

OWN_AT(Kind87Own, step, 0x40);
OWN_AT(Kind87Own, frames, 0x41);
OWN_AT(Kind87Own, done, 0x42);
OWN_AT(Kind87Own, caught, 0x43);
OWN_AT(Kind87Own, risen, 0x44);
OWN_AT(Kind87Own, held, 0x45);

/* kind $8B, a cloud that takes hold of Aladdin (kind8b.c): its own phase at
   +$13; the y its steps move to is a word the original kept at +$49-$4A,
   which own keeps apart (+$4A last): y_limit_low and y_limit_high */
typedef struct Kind8BOwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t phase;              /* +$13: Kind8BGrab's phase: 0 it waits for Aladdin, 1 it keeps him, 2 it waits to again */
    uint8_t unused16[13];       /* +$16-$3F */
    uint8_t grabbed;            /* +$40: set once it has taken hold of Aladdin */
    uint8_t timer;              /* +$41: frames before it ends after that */
    uint8_t unused42[4];        /* +$42-$45 */
    uint8_t count;              /* +$46: phase 2's frames */
    uint8_t ends;               /* +$47: set when it is to end: its wait routine ends the actor */
    uint8_t step;               /* +$48: Kind8BStep's step, 0-8 */
    uint8_t y_limit_low;        /* +$49: the y its steps move to, low byte */
    uint8_t unused4c[4];        /* +$4C-$4F */
    uint8_t y_limit_high;       /* +$4A: its high byte */
} Kind8BOwn;

OWN_AT(Kind8BOwn, phase, 0x13);
OWN_AT(Kind8BOwn, grabbed, 0x40);
OWN_AT(Kind8BOwn, timer, 0x41);
OWN_AT(Kind8BOwn, count, 0x46);
OWN_AT(Kind8BOwn, ends, 0x47);
OWN_AT(Kind8BOwn, step, 0x48);
OWN_AT(Kind8BOwn, y_limit_low, 0x49);
OWN_AT(Kind8BOwn, y_limit_high, 0x4A);

/* kind $8C, a cloud Aladdin bounces off (kind8c.c) */
typedef struct Kind8COwn {
    OwnHead head;
    uint8_t bounced;            /* +$40: set once Aladdin has bounced off it */
    uint8_t timer;              /* +$41: frames left of its part */
} Kind8COwn;

OWN_AT(Kind8COwn, bounced, 0x40);
OWN_AT(Kind8COwn, timer, 0x41);

/* ---- kinds $20-$3F ---- */

/* kind $20, the patrolling guard (kind20.c); ActorKnockedAway keeps its
   count at +$40 (own.knocked) once it is knocked away */
typedef struct Kind20Own {
    OwnHead head;
    uint16_t beat_from;         /* +$40-$41: the x pixels its beat is judged from */
    union {
        struct {
            uint8_t count;      /* +$42: frames left of a step; the daze's frames */
            uint8_t turns;      /* +$43: frames to the next turn while it looks about; while charging, the last picture it sounded on */
        };
        uint16_t pot;           /* +$42-$43: the carrier: its pot's record, an index in g.actors (read by its low byte) */
    };
    uint16_t reach;             /* +$44-$45: its beat's reach from beat_from */
    uint16_t range;             /* +$46-$47: the span of its beat (twice the reach) */
    uint16_t line_step;         /* +$48-$49: ActorSeesPlayerLine's step across, 16 pixels toward Aladdin */
    union {
        uint16_t line_at;       /* +$4C-$4D: ActorSeesPlayerLine's sum of its steps */
        uint8_t charge_frames;  /* +$4C: counts its charge's slowing frames (a byte: it wraps alone) */
    };
    uint8_t slowed;             /* +$4E: nonzero once its charge has slowed below a pixel a frame */
    uint8_t signal;             /* +$4F: the carrier: set by the pot (kind $42): 1 it hit Aladdin, 2 it passed him */
    union {
        uint16_t line_left;     /* +$4A-$4B: ActorSeesPlayerLine's steps left, set as a word */
        uint8_t line_left_low;  /* +$4A: counted down by its low byte alone, as the original's */
    };
} Kind20Own;

OWN_AT(Kind20Own, beat_from, 0x40);
OWN_AT(Kind20Own, count, 0x42);
OWN_AT(Kind20Own, turns, 0x43);
OWN_AT(Kind20Own, pot, 0x42);
OWN_AT(Kind20Own, reach, 0x44);
OWN_AT(Kind20Own, range, 0x46);
OWN_AT(Kind20Own, line_step, 0x48);
OWN_AT(Kind20Own, line_at, 0x4C);
OWN_AT(Kind20Own, charge_frames, 0x4C);
OWN_AT(Kind20Own, slowed, 0x4E);
OWN_AT(Kind20Own, signal, 0x4F);
OWN_AT(Kind20Own, line_left, 0x4A);
OWN_AT(Kind20Own, line_left_low, 0x4A);

/* kind $21 (kind21.c) */
typedef struct Kind21Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a step */
} Kind21Own;

OWN_AT(Kind21Own, frames, 0x40);

/* kind $27 (kind27.c; its wait, Kind27Wait, reads open) */
typedef struct Kind27Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left (the still pose: its frames, from its placement) */
    uint8_t step;               /* +$41: the crosser: the palette fade's step; the waiter: rounds left */
    uint8_t open;               /* +$42: nonzero, it can be touched */
} Kind27Own;

OWN_AT(Kind27Own, frames, 0x40);
OWN_AT(Kind27Own, step, 0x41);
OWN_AT(Kind27Own, open, 0x42);

/* kind $28 (kind28.c) */
typedef struct Kind28Own {
    OwnHead head;
    uint8_t steps;              /* +$40: frames left of its rise */
    uint8_t wave;               /* +$41: its place in the wave (0 to $23) */
    uint8_t frames;             /* +$42: the downed state's frames left */
    uint16_t spawn_wait __attribute__((packed));    /* +$43-$44: the spawner: frames before the next */
    uint8_t up;                 /* +$45: set once it has risen (its wait then stomps or hurts) */
    uint8_t right;              /* +$46: counted each frame it waits facing right */
    uint16_t delay __attribute__((packed));         /* +$47-$48: frames before it rises (ActorFallStart, ActorRiseAfterDelay) */
} Kind28Own;

OWN_AT(Kind28Own, steps, 0x40);
OWN_AT(Kind28Own, wave, 0x41);
OWN_AT(Kind28Own, frames, 0x42);
OWN_AT(Kind28Own, spawn_wait, 0x43);
OWN_AT(Kind28Own, up, 0x45);
OWN_AT(Kind28Own, right, 0x46);
OWN_AT(Kind28Own, delay, 0x47);

/* kind $2A (kind2a.c, with its wait) */
typedef struct Kind2AOwn {
    OwnHead head;
    uint8_t leap;               /* +$40: the leaper: frames left of its leap */
    uint16_t below __attribute__((packed));     /* +$41-$42: the leaper: how far below it he must be */
    uint8_t frames;             /* +$43: frames left of a pace or its flight */
    uint8_t leg;                /* +$44: frames of each pace after the first */
    uint16_t speed __attribute__((packed));     /* +$45-$46: its pacing speed */
    uint8_t downs;              /* +$47: counted each time it is downed; nonzero, its wait no longer animates or tests */
    uint8_t hits;               /* +$48: counted when downed by a shot (its wait) */
    uint8_t bob;                /* +$49: nonzero: it bobs with its frames (its wait) */
    uint8_t right;              /* +$4C: counted when downed facing right (its wait) */
    uint8_t unused4d[3];        /* +$4D-$4F */
    uint8_t bob_frame;          /* +$4A: the frame it last bobbed on */
    uint8_t up;                 /* +$4B: its wait's bob direction */
} Kind2AOwn;

OWN_AT(Kind2AOwn, leap, 0x40);
OWN_AT(Kind2AOwn, below, 0x41);
OWN_AT(Kind2AOwn, frames, 0x43);
OWN_AT(Kind2AOwn, leg, 0x44);
OWN_AT(Kind2AOwn, speed, 0x45);
OWN_AT(Kind2AOwn, downs, 0x47);
OWN_AT(Kind2AOwn, hits, 0x48);
OWN_AT(Kind2AOwn, bob, 0x49);
OWN_AT(Kind2AOwn, right, 0x4C);
OWN_AT(Kind2AOwn, bob_frame, 0x4A);
OWN_AT(Kind2AOwn, up, 0x4B);

/* kind $2B as the walker keeps its bytes (kind2b.c; its wait, Kind2BWait,
   reads stays) */
typedef struct Kind2BOwn {
    OwnHead head;
    uint8_t dir;                /* +$40: its direction along its surface, 0 or 1 */
    uint16_t leg __attribute__((packed));       /* +$41-$42: steps left of its leg */
    uint16_t leg2 __attribute__((packed));      /* +$43-$44: twice its leg */
    uint16_t leg_kept __attribute__((packed));  /* +$45-$46: its leg, for the floor after a drop (its low byte read alone) */
    uint8_t surface;            /* +$47: 0 ceiling, 1 floor, 2-3 walls ($07 bits 0-2 / 2) */
    uint16_t from_x;            /* +$48-$49: the x its range across is judged from */
    uint16_t range;             /* +$4C-$4D: its range across */
    uint8_t stays;              /* +$4E: nonzero: never ended out of range */
    uint8_t unused4f;           /* +$4F */
    uint16_t range2;            /* +$4A-$4B: twice its range */
} Kind2BOwn;

OWN_AT(Kind2BOwn, dir, 0x40);
OWN_AT(Kind2BOwn, leg, 0x41);
OWN_AT(Kind2BOwn, leg2, 0x43);
OWN_AT(Kind2BOwn, leg_kept, 0x45);
OWN_AT(Kind2BOwn, surface, 0x47);
OWN_AT(Kind2BOwn, from_x, 0x48);
OWN_AT(Kind2BOwn, range, 0x4C);
OWN_AT(Kind2BOwn, stays, 0x4E);
OWN_AT(Kind2BOwn, range2, 0x4A);

/* the same bytes as kind $2B's faller (+$07 bit 4) keeps them (its wait,
   Kind2BWait, reads stays and clears landed) */
typedef struct Kind2BFallerOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of its way */
    uint8_t way_frames;         /* +$41: frames of each way */
    uint16_t kept_x;            /* +$42-$43: its x before a step by its partner */
    uint16_t kept_y;            /* +$44-$45: its y */
    uint8_t shakes;             /* +$46 */
    uint8_t surface;            /* +$47 */
    uint8_t unused48;           /* +$48 */
    uint8_t partner_low;        /* +$49: its partner's index in g.actors, low byte (its maker sets it; kind2b.c's partner()) */
    uint8_t unused4c[2];        /* +$4C-$4D */
    uint8_t stays;              /* +$4E */
    uint8_t unused4f;           /* +$4F */
    uint8_t partner_high;       /* +$4A: the index's high byte */
    uint8_t landed;             /* +$4B: set by its partner: its fall or jump is over (its wait clears it) */
} Kind2BFallerOwn;

OWN_AT(Kind2BFallerOwn, frames, 0x40);
OWN_AT(Kind2BFallerOwn, way_frames, 0x41);
OWN_AT(Kind2BFallerOwn, kept_x, 0x42);
OWN_AT(Kind2BFallerOwn, kept_y, 0x44);
OWN_AT(Kind2BFallerOwn, shakes, 0x46);
OWN_AT(Kind2BFallerOwn, surface, 0x47);
OWN_AT(Kind2BFallerOwn, partner_low, 0x49);
OWN_AT(Kind2BFallerOwn, stays, 0x4E);
OWN_AT(Kind2BFallerOwn, partner_high, 0x4A);
OWN_AT(Kind2BFallerOwn, landed, 0x4B);

/* what kind $2B's faller reads of its partner's record (its maker, whose
   code is not converted yet): its own +$13 and +$16 */
typedef struct Kind2BPartnerOwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t phase;              /* +$13: 3, the faller jumps */
    uint8_t ending;             /* +$16: nonzero, the faller ends */
} Kind2BPartnerOwn;

OWN_AT(Kind2BPartnerOwn, phase, 0x13);
OWN_AT(Kind2BPartnerOwn, ending, 0x16);

/* kind $2C (kind2c.c; its wait, Kind2CWait, reads sounds and counts frames) */
typedef struct Kind2COwn {
    OwnHead head;
    uint16_t end_x;             /* +$40-$41: the x pixels where the ride ends */
    uint8_t unused42;           /* +$42 */
    uint8_t frames;             /* +$43: frames to its wait's next sound, from 6 */
    uint8_t sounds;             /* +$44: nonzero while it carries him: its wait's sound */
} Kind2COwn;

OWN_AT(Kind2COwn, end_x, 0x40);
OWN_AT(Kind2COwn, frames, 0x43);
OWN_AT(Kind2COwn, sounds, 0x44);

/* kind $2D (kind2d.c); ActorKnockedAway keeps its count at +$40
   (own.knocked) once it is knocked away */
typedef struct Kind2DOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: the watch's frames left; a copy: frames left of its pose */
    uint8_t arc;                /* +$41: the throw's arc (the copy's +$07, bit 7 set); a copy: its pose (a byte: its sums wrap alone) */
    uint8_t arc_high;           /* +$42: the arc's high byte (always 0: he is 16 or more away) */
    uint8_t pose;               /* +$43: the throw's pose: 4 level, 3 Aladdin above */
    uint8_t unused44;           /* +$44 */
    uint8_t count;              /* +$45: the throw's frames left */
    uint8_t unused46;           /* +$46 */
    uint8_t first;              /* +$47: the throw's frames, by +$07 */
    uint8_t leaves;             /* +$48: the frame left of the throw its copy leaves at */
    uint8_t again;              /* +$49: set once a +$07 = 2 thrower has thrown twice */
    uint8_t unused4c[3];        /* +$4C-$4E */
    uint8_t copy;               /* +$4F: 0 a thrower, 1 a thrown copy (or a thrower hit once) */
    uint8_t stun_frames;        /* +$4A: stunned: frames left */
} Kind2DOwn;

OWN_AT(Kind2DOwn, frames, 0x40);
OWN_AT(Kind2DOwn, arc, 0x41);
OWN_AT(Kind2DOwn, arc_high, 0x42);
OWN_AT(Kind2DOwn, pose, 0x43);
OWN_AT(Kind2DOwn, count, 0x45);
OWN_AT(Kind2DOwn, first, 0x47);
OWN_AT(Kind2DOwn, leaves, 0x48);
OWN_AT(Kind2DOwn, again, 0x49);
OWN_AT(Kind2DOwn, copy, 0x4F);
OWN_AT(Kind2DOwn, stun_frames, 0x4A);

/* kind $2E (kind2e.c): part 0's bytes */
typedef struct Kind2EOwn {
    OwnHead head;
    uint8_t face;               /* +$40: part 0's facing, flipped each step; then the frames left of its sink */
    uint8_t steps;              /* +$41: part 0's steps left */
} Kind2EOwn;

OWN_AT(Kind2EOwn, face, 0x40);
OWN_AT(Kind2EOwn, steps, 0x41);

/* kind $2F (kind2f.c) */
typedef struct Kind2FOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a pose; the walk's frames, low byte (a pose counts it alone, without borrow) */
    uint8_t frames_high;        /* +$41: the walk's frames' high byte */
    uint8_t hits;               /* +$42: counted up by its wait routine when a shot downs it */
} Kind2FOwn;

OWN_AT(Kind2FOwn, frames, 0x40);
OWN_AT(Kind2FOwn, frames_high, 0x41);
OWN_AT(Kind2FOwn, hits, 0x42);

/* kind $30, the pickups (kind30.c; its wait, Kind30Wait, sets shot) */
typedef struct Kind30Own {
    OwnHead head;
    uint8_t unused40[3];        /* +$40-$42 */
    uint8_t shot;               /* +$43: nonzero once a shot has hit it (type 7) */
} Kind30Own;

OWN_AT(Kind30Own, shot, 0x43);

/* kind $31 (kind31.c): the point moves' bytes it sets are own.point's */
typedef struct Kind31Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a wait or a step */
    uint8_t unused41;           /* +$41 */
    uint8_t met;                /* +$42: 0 waiting; 1 met Aladdin (its wait turns it and it can be downed); $80 leaping */
    uint8_t unused43;           /* +$43 */
    union {                     /* +$44-$47, by what it is doing */
        struct {
            uint16_t home_x;    /* +$44-$45: the leap: where it leapt from, pixels */
            uint16_t home_y;    /* +$46-$47 */
        } leap;
        struct {
            uint8_t unused44;
            uint16_t offset __attribute__((packed));    /* +$45-$46: a way's offset added to Aladdin's x */
        } way;
        struct {
            uint8_t unused44;
            uint8_t aim;        /* +$45: the way back, ActorAimAt's direction (over home_x's high byte) */
        } back;
    };
} Kind31Own;

OWN_AT(Kind31Own, frames, 0x40);
OWN_AT(Kind31Own, met, 0x42);
OWN_AT(Kind31Own, leap.home_x, 0x44);
OWN_AT(Kind31Own, leap.home_y, 0x46);
OWN_AT(Kind31Own, way.offset, 0x45);
OWN_AT(Kind31Own, back.aim, 0x45);

/* kind $33, the swinging platform (kind33.c; the placed one keeps only
   partner and shown); ActorHoldPlayer's bytes are own.hold's */
typedef struct Kind33Own {
    OwnHead head;
    uint16_t partner;           /* +$40-$41: the pair's other record, its index in g.actors */
    uint8_t phase;              /* +$42: 0 swinging one way, then 1 the other */
    uint8_t past;               /* +$43: nonzero once this swing is slowing */
    uint16_t accel;             /* +$44-$45: taken from or added to the speed each frame */
    uint16_t speed;             /* +$46-$47: its angle's change a frame */
    uint16_t angle;             /* +$48-$49: its angle; the high byte its direction */
    uint16_t hub_y;             /* +$4C-$4D: the placed one's y pixels, where it swings from */
    uint8_t ridden;             /* +$4E: nonzero while the player stands on it */
    uint8_t shown;              /* +$4F: the placed one: the frame it shows */
    uint16_t hub_x;             /* +$4A-$4B: the placed one's x pixels */
} Kind33Own;

OWN_AT(Kind33Own, partner, 0x40);
OWN_AT(Kind33Own, phase, 0x42);
OWN_AT(Kind33Own, past, 0x43);
OWN_AT(Kind33Own, accel, 0x44);
OWN_AT(Kind33Own, speed, 0x46);
OWN_AT(Kind33Own, angle, 0x48);
OWN_AT(Kind33Own, hub_y, 0x4C);
OWN_AT(Kind33Own, ridden, 0x4E);
OWN_AT(Kind33Own, shown, 0x4F);
OWN_AT(Kind33Own, hub_x, 0x4A);

/* kind $34 (kind34.c) */
typedef struct Kind34Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of its part */
} Kind34Own;

OWN_AT(Kind34Own, frames, 0x40);

/* kind $35 (kind35.c) */
typedef struct Kind35Own {
    OwnHead head;
    uint8_t sparkles;           /* +$40: the sparkles left to leave */
} Kind35Own;

OWN_AT(Kind35Own, sparkles, 0x40);

/* kind $3A (kind3a.c) */
typedef struct Kind3AOwn {
    OwnHead head;
    uint8_t shown;              /* +$40: the frame it last gave Aladdin a picture for ($FF: none) */
    uint8_t unused41;           /* +$41 */
    uint8_t set;                /* +$42: set to 1 at its start; nothing reads it */
    uint8_t let_go;             /* +$43: frames left of its pause after letting him go */
} Kind3AOwn;

OWN_AT(Kind3AOwn, shown, 0x40);
OWN_AT(Kind3AOwn, set, 0x42);
OWN_AT(Kind3AOwn, let_go, 0x43);

/* kind $3B (kind3b.c): the carriers' bytes it uses (ActorTestCarries' box
   and kept place) are own.carry's */
typedef struct Kind3BOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left; the switch: how far below its rest it is (its wait sets it) */
    uint8_t run;                /* +$41: frames of a run after the first */
    uint8_t toggled;            /* +$42: the switch: nonzero once it toggled; the marker: the flag shown */
    uint8_t unused43;           /* +$43: (own.carry's rides) */
    int8_t state;               /* +$44: the switch: 0 up, positive down, negative coming back up (ActorLiftPlayerStep's step, own.carry.lift) */
    uint8_t quarter;            /* +$45: the track: the quarter's high byte, then the direction after a spot */
    uint8_t turn;               /* +$46: the track: added to the direction at each step to a spot */
    uint8_t unused47[7];        /* +$47-$49, $4C-$4F (own.carry's kept x and box, on the track) */
    uint16_t rest_y;            /* +$4A-$4B: the switch: its y pixels at rest */
} Kind3BOwn;

OWN_AT(Kind3BOwn, frames, 0x40);
OWN_AT(Kind3BOwn, run, 0x41);
OWN_AT(Kind3BOwn, toggled, 0x42);
OWN_AT(Kind3BOwn, state, 0x44);
OWN_AT(Kind3BOwn, quarter, 0x45);
OWN_AT(Kind3BOwn, turn, 0x46);
OWN_AT(Kind3BOwn, rest_y, 0x4A);

/* kind $3C (kind3c.c) */
typedef struct Kind3COwn {
    OwnHead head;
    uint8_t leg;                /* +$40: frames left before its vertical speed turns */
} Kind3COwn;

OWN_AT(Kind3COwn, leg, 0x40);

/* kind $3D as the riding thing keeps its bytes (kind3d.c); the keeper's
   are own.keeper's (ActorEndFarWithChildren's) */
typedef struct Kind3DOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a bob move */
    uint16_t x_was __attribute__((packed));     /* +$41-$42: x_count as it was the frame before */
    uint16_t y_was __attribute__((packed));     /* +$43-$44: y_count as it was (its low byte read alone) */
    uint16_t x_count __attribute__((packed));   /* +$45-$46: nonzero: the player within its box across */
    uint16_t y_count __attribute__((packed));   /* +$47-$48: in the box up and down */
    uint8_t ridden;             /* +$49: nonzero: the player rides it */
    KeptSpot kept;              /* +$4C-$4F: its place, kept each frame (ActorKeepSpot) for the ride */
    uint8_t unused4a;           /* +$4A */
    uint8_t no_hurt;            /* +$4B: nonzero: touching it from below does not hurt */
} Kind3DOwn;

OWN_AT(Kind3DOwn, frames, 0x40);
OWN_AT(Kind3DOwn, x_was, 0x41);
OWN_AT(Kind3DOwn, y_was, 0x43);
OWN_AT(Kind3DOwn, x_count, 0x45);
OWN_AT(Kind3DOwn, y_count, 0x47);
OWN_AT(Kind3DOwn, ridden, 0x49);
OWN_AT(Kind3DOwn, kept, 0x4C);
OWN_AT(Kind3DOwn, no_hurt, 0x4B);

/* kind $3E (kind3e.c): ActorSpawnLookWait's kind is own.point's */
typedef struct Kind3EOwn {
    OwnHead head;
    uint8_t left;               /* +$40: frames left of its pause after a spawn */
    uint8_t pause;              /* +$41: its pause's length (128 frames) */
} Kind3EOwn;

OWN_AT(Kind3EOwn, left, 0x40);
OWN_AT(Kind3EOwn, pause, 0x41);

/* kind $3F (kind3f.c): the ride test's bytes are own.carry's */
typedef struct Kind3FOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of its crumbling */
    uint8_t unused41;           /* +$41 */
    uint8_t carrying;           /* +$42: nonzero, its wait tests the ride; frames left once ridden */
} Kind3FOwn;

OWN_AT(Kind3FOwn, frames, 0x40);
OWN_AT(Kind3FOwn, carrying, 0x42);

/* ---- kinds $38-$53 ---- */

/* the carrier pair (carrier_pair.c): the sender (kind $97 with +$07 bit 0
   set; with it clear, the dropper, which keeps its timer, sent count and
   child here too), the carrier (kind $38) and the thing it holds (kind
   $53), each knowing the others by their records' indices in g.actors (16
   bits, the high byte 0) */
typedef struct PairOwn {
    OwnHead head;
    uint8_t timer;              /* +$40: the sender and the dropper: frames left to wait */
    uint8_t busy;               /* +$41: the sender and the dropper: counted up with each carrier or child sent (nonzero: one is out) */
    uint8_t unused42[3];        /* +$42-$44 */
    uint8_t let_go;             /* +$45: the carrier: set once it flies up, having let the thing go (cleared as it is sent); the thing: its holder's, once let go */
    uint8_t hit;                /* +$46: the carrier: Kind37Wait's: 1 bounced on, 2 downed by a shot (cleared as it is sent) */
    uint8_t unused47[3];        /* +$47-$49 */
    uint16_t sender;            /* +$4C-$4D: the carrier and the thing: the sender's record */
    uint16_t other;             /* +$4E-$4F: the carrier and the thing: the other's record; the sender: its carrier's, the dropper: its child's */
    uint8_t taken;              /* +$4A: the sender: its place in g.free_pool of the records ActorFreeListTake gave, counted on with each carrier made */
    uint8_t live;               /* +$4B: the sender: its pairs live, counted up as each is sent and down as each piece ends (at 4 or more it waits) */
} PairOwn;

OWN_AT(PairOwn, timer, 0x40);
OWN_AT(PairOwn, busy, 0x41);
OWN_AT(PairOwn, let_go, 0x45);
OWN_AT(PairOwn, hit, 0x46);
OWN_AT(PairOwn, sender, 0x4C);
OWN_AT(PairOwn, other, 0x4E);
OWN_AT(PairOwn, taken, 0x4A);
OWN_AT(PairOwn, live, 0x4B);

/* kind $38, the carrier (its pair's bytes are PairOwn's; +$47 is
   ActorYByFrame47's, own.frame_kept) */
typedef struct Kind38Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a pause */
    uint8_t unused41[7];        /* +$41-$47 */
    uint8_t side;               /* +$48: the side Aladdin is on (ActorSideOfPlayer) */
    uint8_t checks;             /* +$49: near checks left before it may turn */
    uint8_t unused4c[4];        /* +$4C-$4F */
    uint8_t unread4a;           /* +$4A: 0 at its start, as the original's (no code of kind $38 reads it) */
    uint8_t unread4b;           /* +$4B: 8 at its start, the same */
} Kind38Own;

OWN_AT(Kind38Own, frames, 0x40);
OWN_AT(Kind38Own, side, 0x48);
OWN_AT(Kind38Own, checks, 0x49);
OWN_AT(Kind38Own, unread4a, 0x4A);
OWN_AT(Kind38Own, unread4b, 0x4B);

/* kind $53, the thing a carrier holds (its pair's bytes are PairOwn's) */
typedef struct Kind53Own {
    OwnHead head;
    uint8_t bounces;            /* +$40: bounces left; then frames left breaking */
} Kind53Own;

OWN_AT(Kind53Own, bounces, 0x40);

/* kind $41 (its rise, hops and spawns use own.point: +$45-$46, +$4D) */
typedef struct Kind41Own {
    OwnHead head;
    uint8_t unused40;           /* +$40 */
    uint8_t pause;              /* +$41: the maker: frames between its walkers (0: 256) */
    uint8_t active;             /* +$42: nonzero: the walker (Kind41Wait: it turns shots back, Aladdin can stand on it) */
    uint8_t frames;             /* +$43: Kind41Wait: frames before he can stand on it again */
    uint8_t unused44[4];        /* +$44-$47 */
    uint16_t x_limit;           /* +$48-$49: a timed maker's walker: the maker's x pixels, which its side is judged by (Kind41Wait) */
    uint8_t unused4c[4];        /* +$4C-$4F */
    uint16_t y_limit;           /* +$4A-$4B: and its y pixels: below them it may end */
} Kind41Own;

OWN_AT(Kind41Own, pause, 0x41);
OWN_AT(Kind41Own, active, 0x42);
OWN_AT(Kind41Own, frames, 0x43);
OWN_AT(Kind41Own, x_limit, 0x48);
OWN_AT(Kind41Own, y_limit, 0x4A);

/* kind $42, the pot a kind $20 guard carries */
typedef struct Kind42Own {
    OwnHead head;
    union {
        uint16_t carrier_link;  /* +$40-$41: as the guard (kind20.c) writes it, a word: its record's index, the high byte 0 */
        struct {
            uint8_t carrier;    /* +$40: its guard, as its index in g.actors */
            uint8_t left;       /* +$41: frames left of its breaking */
        };
    };
} Kind42Own;

OWN_AT(Kind42Own, carrier_link, 0x40);
OWN_AT(Kind42Own, carrier, 0x40);
OWN_AT(Kind42Own, left, 0x41);

/* kind $43 (its carrying uses own.carry: +$43, +$4C; its pieces' kind is
   own.point's spawn_kind, +$4D) */
typedef struct Kind43Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left; then the pieces left to spawn */
    uint8_t unused41;           /* +$41 */
    uint8_t carrying;           /* +$42: the carry count (its wait's ride test runs while it is nonzero) */
} Kind43Own;

OWN_AT(Kind43Own, frames, 0x40);
OWN_AT(Kind43Own, carrying, 0x42);

/* kind $44 */
typedef struct Kind44Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left */
} Kind44Own;

OWN_AT(Kind44Own, frames, 0x40);

/* kinds $46 and $62, the thing that catches Aladdin */
typedef struct Kind46Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames, or shake steps, left */
    uint8_t fly_left;           /* +$41: a piece: frames left of the fly-off */
    uint8_t kind62;             /* +$42: 0 kind $46, 1 kind $62 */
    uint8_t dropped;            /* +$43: nonzero, straight to the shake, the player not moved */
    uint8_t held;               /* +$44: nonzero, it holds the player */
} Kind46Own;

OWN_AT(Kind46Own, frames, 0x40);
OWN_AT(Kind46Own, fly_left, 0x41);
OWN_AT(Kind46Own, kind62, 0x42);
OWN_AT(Kind46Own, dropped, 0x43);
OWN_AT(Kind46Own, held, 0x44);

/* kind $4B, a figure that sticks to another record (Actor.next) */
typedef struct Kind4BOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left */
    uint8_t shown;              /* +$41: the $07 its animation was last set from */
} Kind4BOwn;

OWN_AT(Kind4BOwn, frames, 0x40);
OWN_AT(Kind4BOwn, shown, 0x41);

/* the record a kind $4B figure sticks to: its +$40, the figure's $07 */
typedef struct LeadOwn {
    OwnHead head;
    uint8_t pose;               /* +$40: the pose its figure shows (its animation less 5) */
} LeadOwn;

OWN_AT(LeadOwn, pose, 0x40);

/* kind $4C */
typedef struct Kind4COwn {
    OwnHead head;
    uint8_t count;              /* +$40: frames of its animation left */
    uint8_t wait_frames;        /* +$41: its long wait: frames left of a round ($A0 the first, then 256: it runs on from 0) */
    uint8_t wait_rounds;        /* +$42: the rounds left ($8C); two counts, each counted down on its own, not a word */
} Kind4COwn;

OWN_AT(Kind4COwn, count, 0x40);
OWN_AT(Kind4COwn, wait_frames, 0x41);
OWN_AT(Kind4COwn, wait_rounds, 0x42);

/* kind $4D (its flag is own.flag's) */
typedef struct Kind4DOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left */
    uint8_t unused41;           /* +$41: own.flag.mask */
    uint8_t hits;               /* +$42: set when it is hit (by its hit code); 1 the first time */
} Kind4DOwn;

OWN_AT(Kind4DOwn, frames, 0x40);
OWN_AT(Kind4DOwn, hits, 0x42);

/* kind $4E */
typedef struct Kind4EOwn {
    OwnHead head;
    uint8_t unused40;           /* +$40 */
    uint8_t pose;               /* +$41: the animation of the squash or spring step */
    uint8_t still;              /* +$42: nonzero: Aladdin does not bounce on it (while it springs) */
} Kind4EOwn;

OWN_AT(Kind4EOwn, pose, 0x41);
OWN_AT(Kind4EOwn, still, 0x42);

/* kind $4F (its bit in g.opened_flags is own.flag.mask, ActorVariantChildStep's; its ring own.ring) */
typedef struct Kind4FOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a pause */
    uint8_t unused41;           /* +$41: own.flag.mask */
    uint8_t struck;             /* +$42: set when it is struck (by its wait routine), or at once when already open */
} Kind4FOwn;

OWN_AT(Kind4FOwn, frames, 0x40);
OWN_AT(Kind4FOwn, struck, 0x42);

/* kind $50 */
typedef struct Kind50Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of its wait below or on top */
    uint8_t top;                /* +$41: frames it waits each time ($20 or $40) */
    uint8_t step;               /* +$42: frames left of a step */
    uint8_t pose;               /* +$43: its animation: 6 down, 0 up */
    uint8_t low;                /* +$44: its second state: 7 once its pose came to the lowest of its fall */
    uint8_t downed;             /* +$45: counted up by Kind50Wait when a shot downs it facing right */
} Kind50Own;

OWN_AT(Kind50Own, frames, 0x40);
OWN_AT(Kind50Own, top, 0x41);
OWN_AT(Kind50Own, step, 0x42);
OWN_AT(Kind50Own, pose, 0x43);
OWN_AT(Kind50Own, low, 0x44);
OWN_AT(Kind50Own, downed, 0x45);

/* kind $51 */
typedef struct Kind51Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of what it is doing */
    uint8_t landable;           /* +$41: nonzero while it is up and Aladdin can land on it (ActorWaitWake) */
} Kind51Own;

OWN_AT(Kind51Own, frames, 0x40);
OWN_AT(Kind51Own, landable, 0x41);

/* kind $52 */
typedef struct Kind52Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of what it is doing */
    uint8_t rest;               /* +$41: frames left before it may strike again */
    uint8_t spare;              /* +$42: counted down each frame; set only by Kind52SpareWay (dead) */
    uint8_t turn_in;            /* +$43: the variant: frames left to its next turn */
    uint8_t life;               /* +$44: the variant: frames left of turning toward the player */
    uint8_t unused45;           /* +$45 */
    uint8_t done_turning;       /* +$46: the variant: nonzero once its turning time is over */
    uint8_t hit_frames;         /* +$47: the second entry's frames left */
    uint8_t shootable;          /* +$48: nonzero, Kind52Wait tests shots on it */
} Kind52Own;

OWN_AT(Kind52Own, frames, 0x40);
OWN_AT(Kind52Own, rest, 0x41);
OWN_AT(Kind52Own, spare, 0x42);
OWN_AT(Kind52Own, turn_in, 0x43);
OWN_AT(Kind52Own, life, 0x44);
OWN_AT(Kind52Own, done_turning, 0x46);
OWN_AT(Kind52Own, hit_frames, 0x47);
OWN_AT(Kind52Own, shootable, 0x48);

/* ---- kinds $54-$5F ---- */

/* kinds $54 and $55 (kind54.c): drops that trail copies of themselves */
typedef struct Kind54Own {
    OwnHead head;
    uint8_t frames;             /* +$40: the drop's frames left */
    int8_t last_top;            /* +$41: its speed down's top byte last frame */
    uint8_t trail;              /* +$42: frames to its next trailing copy */
    uint16_t home_a __attribute__((packed));    /* +$43-$44: kind $54: its y at rest; kind $55: its x */
    uint16_t home_b __attribute__((packed));    /* +$45-$46: kind $55: its y at rest */
    uint8_t unused47[6];        /* +$47-$49, $4C-$4E */
    uint8_t copier_answer;      /* +$4F: the copier test's answer (0 on the retail board) */
} Kind54Own;

OWN_AT(Kind54Own, frames, 0x40);
OWN_AT(Kind54Own, last_top, 0x41);
OWN_AT(Kind54Own, trail, 0x42);
OWN_AT(Kind54Own, home_a, 0x43);
OWN_AT(Kind54Own, home_b, 0x45);
OWN_AT(Kind54Own, copier_answer, 0x4F);

/* kind $56 (kind56.c) */
typedef struct Kind56Own {
    OwnHead head;
    uint8_t steps;              /* +$40: the frames left of its first run */
} Kind56Own;

OWN_AT(Kind56Own, steps, 0x40);

/* kind $57 (kind57.c); its stomps left are head.health */
typedef struct Kind57Own {
    OwnHead head;
    uint8_t steps;              /* +$40: frames left of a move */
    uint8_t unused41;           /* +$41 */
    uint8_t touch;              /* +$42: its wait: 0 touching it hurts Aladdin; positive, he stomps it or is hurt; negative, nothing */
    uint8_t mode;               /* +$43: its wait: 0 in play; 1 still; 2 up, posed by its vertical speed's sign */
    uint8_t faces;              /* +$44: its wait: nonzero, it turns to face Aladdin */
} Kind57Own;

OWN_AT(Kind57Own, steps, 0x40);
OWN_AT(Kind57Own, touch, 0x42);
OWN_AT(Kind57Own, mode, 0x43);
OWN_AT(Kind57Own, faces, 0x44);

/* kind $58 (kind58_start.c); +$43-$44 and the carry's places are own.carry's */
typedef struct Kind58Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of this leg or rest */
    uint8_t leg;                /* +$41: frames of its first leg (a half leg); the others are twice */
    uint8_t copier;             /* +$42: frames to the copier test (counted by nothing that reads it here) */
    uint8_t unused43[2];        /* +$43-$44: own.carry.rides, own.carry.lift */
    uint8_t pose;               /* +$45: its animation: 0, 1 ridden, 3 the variant, 4/5 hung from, $FF Aladdin dead */
} Kind58Own;

OWN_AT(Kind58Own, frames, 0x40);
OWN_AT(Kind58Own, leg, 0x41);
OWN_AT(Kind58Own, copier, 0x42);
OWN_AT(Kind58Own, pose, 0x45);

/* kind $59 (kind59.c): the counts shown */
typedef struct Kind59Own {
    OwnHead head;
    uint8_t shown;              /* +$40: the gems' or apples' count shown ($FF: none yet) */
    uint8_t row_shown;          /* +$41: a row lamp's pose shown */
    uint8_t unused42;           /* +$42 */
    uint8_t row;                /* +$43: a row lamp: its number from 1 */
    uint8_t row_at;             /* +$44: a row lamp: 4 times its number less 1, into the lamps' places */
    uint8_t lives_shown;        /* +$45: the lives shown ($FF: none yet) */
} Kind59Own;

OWN_AT(Kind59Own, shown, 0x40);
OWN_AT(Kind59Own, row_shown, 0x41);
OWN_AT(Kind59Own, row, 0x43);
OWN_AT(Kind59Own, row_at, 0x44);
OWN_AT(Kind59Own, lives_shown, 0x45);

/* kind $5B (kind5b.c); +$43 and the carry's box are own.carry's */
typedef struct Kind5BOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of the fall */
    uint8_t kept_07;            /* +$41: its +$07, kept over the copy's spawn */
    uint8_t falling;            /* +$42: set while the bit 7 kind falls (its wait routine reads it) */
} Kind5BOwn;

OWN_AT(Kind5BOwn, frames, 0x40);
OWN_AT(Kind5BOwn, kept_07, 0x41);
OWN_AT(Kind5BOwn, falling, 0x42);

/* kind $5C (kind5c.c), the Genie's head of level 8: it keeps its own values
   at +$13 and +$16-$18 too */
typedef struct Kind5COwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t bob;                /* +$13: ActorBobAboutLine's state */
    uint16_t path __attribute__((packed));      /* +$16-$17: its path's place, k5c_path's word */
    uint8_t first_done;         /* +$18: nonzero once its first child is made */
    uint8_t unused29[10];       /* +$29-$2A, $35-$36, $3A-$3F */
    uint16_t line;              /* +$40-$41: the y it bobs about */
    uint16_t target;            /* +$42-$43: the point it flies to, x pixels */
    uint16_t top_speed;         /* +$44-$45: its speed's limit by distance (8.8) */
    uint16_t speed;             /* +$46-$47: its speed across (8.8) */
    uint8_t step;               /* +$48: its speed's change a frame */
    uint8_t heading;            /* +$49: the way it moves: 0 right, 1 left */
    uint8_t unused4c[2];        /* +$4C-$4D */
    uint8_t gone;               /* +$4E: counted up as it ends (its clouds read it: Kind5DParentGone) */
    uint8_t unused4f;           /* +$4F */
    uint8_t at;                 /* +$4A: its point's offset in the path */
} Kind5COwn;

OWN_AT(Kind5COwn, bob, 0x13);
OWN_AT(Kind5COwn, path, 0x16);
OWN_AT(Kind5COwn, first_done, 0x18);
OWN_AT(Kind5COwn, line, 0x40);
OWN_AT(Kind5COwn, target, 0x42);
OWN_AT(Kind5COwn, top_speed, 0x44);
OWN_AT(Kind5COwn, speed, 0x46);
OWN_AT(Kind5COwn, step, 0x48);
OWN_AT(Kind5COwn, heading, 0x49);
OWN_AT(Kind5COwn, gone, 0x4E);
OWN_AT(Kind5COwn, at, 0x4A);

/* kind $5D (kind5d.c), a cloud kind $5C makes (its rise, Kind5DRiseBegin and
   Kind5DRiseFrame, serves kinds $8B and $8C too): it keeps its own value at
   +$13 and its place (ActorKeepSpot) at +$4C */
typedef struct Kind5DOwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t state;              /* +$13: its wait routine's step: 2 starts its end at once */
    uint8_t unused16[13];       /* +$16-$3F */
    uint8_t landed;             /* +$40: counted up when Aladdin first lands on it (its maker waits for it) */
    uint8_t count;              /* +$41: frames to its next sparkle as it rises; its wait's frames */
    uint8_t height_at;          /* +$42: its height's offset in its heights */
    uint8_t unused43[4];        /* +$43-$46 */
    uint8_t rise_cleared;       /* +$47: cleared as it rises (read by nothing found) */
    uint8_t on;                 /* +$48: nonzero when Aladdin landed on it this frame */
    uint8_t was_on;             /* +$49: on as the frame before (its wait keeps it) */
    KeptSpot kept;              /* +$4C-$4F: its place (ActorKeepSpot) */
    uint8_t go;                 /* +$4A: nonzero once he has landed: its wait starts its end */
} Kind5DOwn;

OWN_AT(Kind5DOwn, state, 0x13);
OWN_AT(Kind5DOwn, landed, 0x40);
OWN_AT(Kind5DOwn, count, 0x41);
OWN_AT(Kind5DOwn, height_at, 0x42);
OWN_AT(Kind5DOwn, rise_cleared, 0x47);
OWN_AT(Kind5DOwn, on, 0x48);
OWN_AT(Kind5DOwn, was_on, 0x49);
OWN_AT(Kind5DOwn, kept, 0x4C);
OWN_AT(Kind5DOwn, go, 0x4A);

/* kind $5E (kind_5e.c) */
typedef struct Kind5EOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left */
} Kind5EOwn;

OWN_AT(Kind5EOwn, frames, 0x40);

/* kind $5F (kind5f.c), a brief picture */
typedef struct Kind5FOwn {
    OwnHead head;
    uint8_t left;               /* +$40: frames left of its showing */
} Kind5FOwn;

OWN_AT(Kind5FOwn, left, 0x40);

/* ---- kinds $61-$6E ---- */

/* kinds $61 and $64, the pads that bounce Aladdin (kind61.c) */
typedef struct Kind61Own {
    OwnHead head;
    uint8_t wait;               /* +$40: frames before it can bounce him again */
    uint8_t keep_x;             /* +$41: 0 (kind $61): his x is set to its own */
} Kind61Own;

OWN_AT(Kind61Own, wait, 0x40);
OWN_AT(Kind61Own, keep_x, 0x41);

/* kind $63, the thrower (kind63.c). Its throws (kind $A2) count it back:
   one coming home takes 1 from +$42-$43 as a word (its borrow reaching hit),
   one struck from +$42 alone; +$47 tells them it was hit */
typedef struct Kind63Own {
    OwnHead head;               /* head.health: 1 at its start */
    uint8_t unused40[2];        /* +$40-$41 */
    union {
        uint16_t out_and_hit;   /* +$42-$43 as a word: a throw coming home counts it down so (kind_a2.c), borrowing from hit when
                                   out is 0, as the original's DEC of the word does */
        struct {
            uint8_t out;        /* +$42: its throws still flying (ActorSpawnA2 counts them; a struck throw takes one from this byte alone) */
            uint8_t hit;        /* +$43: nonzero while it shows being hit: no shot test then */
        };
    };
    uint8_t aim;                /* +$44: how far below it he is: 2 near, 1 farther, 0 farthest */
    uint8_t unused45;           /* +$45 */
    uint8_t out_hit;            /* +$46: its throws flying as a shot found it (shot_hit_face) */
    uint8_t gone;               /* +$47: counted up each frame it is out of range, and when knocked */
    uint16_t shot_x;            /* +$48-$49: where the shot that hit it was (pixels): its pair starts there */
    uint8_t unused4c[4];        /* +$4C-$4F */
    uint16_t shot_y;            /* +$4A-$4B */
} Kind63Own;

OWN_AT(Kind63Own, out_and_hit, 0x42);
OWN_AT(Kind63Own, out, 0x42);
OWN_AT(Kind63Own, hit, 0x43);
OWN_AT(Kind63Own, aim, 0x44);
OWN_AT(Kind63Own, out_hit, 0x46);
OWN_AT(Kind63Own, gone, 0x47);
OWN_AT(Kind63Own, shot_x, 0x48);
OWN_AT(Kind63Own, shot_y, 0x4A);

/* kind $65, the count of continues (kind65.c) */
typedef struct Kind65Own {
    OwnHead head;
    uint8_t shown;              /* +$40: the count it shows */
} Kind65Own;

OWN_AT(Kind65Own, shown, 0x40);

/* kind $66, the platforms, the lift and the gate (kind66.c) */
typedef struct Kind66Own {
    OwnHead head;
    uint8_t count;              /* +$40: frames left of a stroke */
    uint8_t period;             /* +$41: a stroke's frames */
    uint16_t top;               /* +$42-$43: its y pixels as it starts */
    uint8_t go;                 /* +$44: nonzero: signalled to move (by the lift's Kind66TellOthers) */
    uint8_t signal;             /* +$45: what the lift sets in its kind's go */
    uint16_t highest;           /* +$46-$47: its highest point: top less $38 */
    uint8_t step;               /* +$48: Kind66Wobble's count */
    union {
        /* a gate: the record that spawned it, an index in g.actors. The
           original's word is +$49-$4A; here its high byte is own's next place,
           +$4C (the lift's pause), where it has always been kept */
        uint16_t parent __attribute__((packed));
        struct {
            uint8_t unused49;   /* +$49 */
            uint8_t pause;      /* +$4C: the lift: frames before it takes him again */
        } lift;
    };
    uint8_t unused4d[3];        /* +$4D-$4F */
    uint8_t unused4a;           /* +$4A */
    uint8_t held;               /* +$4B: nonzero: no touch or shot tests in its wait */
} Kind66Own;

OWN_AT(Kind66Own, count, 0x40);
OWN_AT(Kind66Own, period, 0x41);
OWN_AT(Kind66Own, top, 0x42);
OWN_AT(Kind66Own, go, 0x44);
OWN_AT(Kind66Own, signal, 0x45);
OWN_AT(Kind66Own, highest, 0x46);
OWN_AT(Kind66Own, step, 0x48);
OWN_AT(Kind66Own, parent, 0x49);
OWN_AT(Kind66Own, lift.pause, 0x4C);
OWN_AT(Kind66Own, held, 0x4B);

/* kind $67, the backdrop's drift (kind67.c) */
typedef struct Kind67Own {
    OwnHead head;
    uint16_t frames;            /* +$40-$41: frames left of the drift at full speed */
    uint16_t speed;             /* +$42-$43: fractions of a pixel a frame */
} Kind67Own;

OWN_AT(Kind67Own, frames, 0x40);
OWN_AT(Kind67Own, speed, 0x42);

/* kind $68, the block platform (kind68.c): its +$16-$17 are its own. Its
   way, its leg's count, its pause and the rider's x are in Actor's speed and
   acceleration fields (way_back, leg_blocks, rider_x, rider_pause) */
typedef struct Kind68Own {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t phase;              /* +$13: (OwnHead's) */
    uint8_t rider_on;           /* +$16: 1 while Aladdin rides it this frame */
    uint8_t rider_was_on;       /* +$17: rider_on the frame before */
    uint8_t unused18;           /* +$18 */
    uint8_t unused29[2];        /* +$29-$2A */
    uint16_t stomped_at;        /* +$35-$36: (OwnHead's) */
    uint8_t unused3a[6];        /* +$3A-$3F */
    union {
        uint16_t first_wait;    /* +$40-$41: frames of its first wait */
        uint8_t pause;          /* +$40: later frames left of its pause at a leg's end (its low byte alone) */
    };
    uint16_t block_x;           /* +$42-$43: where its next blocks are written */
    uint16_t block_y;           /* +$44-$45 */
    uint8_t unused46;           /* +$46 */
    uint8_t shape;              /* +$47: its shape (bit 0 of its ways) */
    uint8_t cleared48;          /* +$48: cleared at its start, read by nothing found */
    uint8_t last_x;             /* +$49: its x pixels' low byte when it last wrote */
    KeptSpot kept;              /* +$4C-$4F: its kept place (ActorKeepSpot) */
    uint8_t alt;                /* +$4A: bit 0 flips at each block step */
} Kind68Own;

OWN_AT(Kind68Own, rider_on, 0x16);
OWN_AT(Kind68Own, rider_was_on, 0x17);
OWN_AT(Kind68Own, stomped_at, 0x35);
OWN_AT(Kind68Own, first_wait, 0x40);
OWN_AT(Kind68Own, pause, 0x40);
OWN_AT(Kind68Own, block_x, 0x42);
OWN_AT(Kind68Own, block_y, 0x44);
OWN_AT(Kind68Own, shape, 0x47);
OWN_AT(Kind68Own, cleared48, 0x48);
OWN_AT(Kind68Own, last_x, 0x49);
OWN_AT(Kind68Own, kept, 0x4C);
OWN_AT(Kind68Own, alt, 0x4A);

/* kind $6B (kind6b.c) */
typedef struct Kind6BOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a walk */
} Kind6BOwn;

OWN_AT(Kind6BOwn, frames, 0x40);

/* kind $6D, the pots and the like (kind6d.c); its +$49 is ActorYByFrame's
   (own.frame_kept.frame) */
typedef struct Kind6DOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a leg, a turn or a wait */
    uint8_t turns;              /* +$41: the homing way's turns left; then its turn step (1 or $FF) */
    uint8_t unused42[5];        /* +$42-$46 */
    uint8_t step;               /* +$47: the spawner's own +$07, kept while a child is made */
    uint8_t downed;             /* +$48: counted up by its wait as a shot downs it */
} Kind6DOwn;

OWN_AT(Kind6DOwn, frames, 0x40);
OWN_AT(Kind6DOwn, turns, 0x41);
OWN_AT(Kind6DOwn, step, 0x47);
OWN_AT(Kind6DOwn, downed, 0x48);

/* kind $6E, drawn as the backdrop's picture (kind6e.c) */
typedef struct Kind6EOwn {
    OwnHead head;
    uint8_t step;               /* +$40: the spawner's offset in its list; else frames left of a stretch */
    uint8_t picture_at;         /* +$41: the offset of its picture's frame */
    uint8_t picture_time;       /* +$42: frames left of the frame */
    uint16_t ramp __attribute__((packed));  /* +$43-$44: its gravity ramp, the high byte the gravity */
    uint8_t unused45[2];        /* +$45-$46 */
    uint8_t pairs_at;           /* +$47: its offset in the pairs */
    uint8_t sound_time;         /* +$48: frames to Kind6EWait's next sound */
    uint8_t quiet;              /* +$49: nonzero, Kind6EWait sounds no more */
    uint16_t kept_x;            /* +$4C-$4D: its x kept while the touch is tested */
} Kind6EOwn;

OWN_AT(Kind6EOwn, step, 0x40);
OWN_AT(Kind6EOwn, picture_at, 0x41);
OWN_AT(Kind6EOwn, picture_time, 0x42);
OWN_AT(Kind6EOwn, ramp, 0x43);
OWN_AT(Kind6EOwn, pairs_at, 0x47);
OWN_AT(Kind6EOwn, sound_time, 0x48);
OWN_AT(Kind6EOwn, quiet, 0x49);
OWN_AT(Kind6EOwn, kept_x, 0x4C);

/* ---- kinds $70-$A7 ---- */

/* kind $70: the flier that carries the escort (kind70_start.c) */
typedef struct Kind70Own {
    OwnHead head;
    uint8_t carrying;           /* +$40: frames of the first flight; then nonzero while it carries the escort */
} Kind70Own;

OWN_AT(Kind70Own, carrying, 0x40);

/* kind $71: the pacer (kind71.c) */
typedef struct Kind71Own {
    OwnHead head;
    uint8_t unused40[2];        /* +$40-$41 */
    uint8_t leg;                /* +$42: frames left of a pace leg */
} Kind71Own;

OWN_AT(Kind71Own, leg, 0x42);

/* kind $76: its own palette faded away (kind76.c) */
typedef struct Kind76Own {
    OwnHead head;
    uint8_t fade;               /* +$40: the fade's step, 0 down to -$1F (a signed byte, kept as the original's byte) */
} Kind76Own;

OWN_AT(Kind76Own, fade, 0x40);

/* kind $77: a platform that rides off with Aladdin (kind77.c); its +$13 is
   ActorHoldPlayer's own.hold.held_at */
typedef struct Kind77Own {
    OwnHead head;
    uint8_t on;                 /* +$40: nonzero while Aladdin stands on it this frame */
    uint16_t speed_cap __attribute__((packed));     /* +$41-$42: it speeds up while its speed's low word is below this */
    uint16_t end_x __attribute__((packed));         /* +$43-$44: it moves while its x pixels are below this */
} Kind77Own;

OWN_AT(Kind77Own, on, 0x40);
OWN_AT(Kind77Own, speed_cap, 0x41);
OWN_AT(Kind77Own, end_x, 0x43);

/* kind $79 (kind79.c) */
typedef struct Kind79Own {
    OwnHead head;
    uint8_t frames;             /* +$40: the second entry's sink, frames left */
    uint8_t hit;                /* +$41: counted up by its second entry; nonzero, its wait routine tests nothing */
    uint8_t taken;              /* +$42: nonzero, it is taken up and goes on */
    uint8_t shots;              /* +$43: counted up each frame a shot reaches it */
    uint8_t unused44;           /* +$44: Kind79SlotClear's offset (not kept) */
    uint16_t first_y __attribute__((packed));       /* +$45-$46: the first of a pair: its y pixels as it was placed */
    uint8_t wait;               /* +$47: frames left before it can be taken up (counted down) */
    uint8_t unused48;           /* +$48 */
    uint8_t low;                /* +$49: nonzero, it came up past y $0032: state $8C each frame */
} Kind79Own;

OWN_AT(Kind79Own, frames, 0x40);
OWN_AT(Kind79Own, hit, 0x41);
OWN_AT(Kind79Own, taken, 0x42);
OWN_AT(Kind79Own, shots, 0x43);
OWN_AT(Kind79Own, first_y, 0x45);
OWN_AT(Kind79Own, wait, 0x47);
OWN_AT(Kind79Own, low, 0x49);

/* kind $7C: the backdrop's mover (kind7c.c) */
typedef struct Kind7COwn {
    OwnHead head;
    uint16_t move_frames;       /* +$40-$41: frames left of its move ($0333) */
    uint8_t hum;                /* +$42: frames until its hum is queued again (bit 7 set past 0: queued then) */
    uint8_t sounded;            /* +$43: nonzero, its end sound was queued */
} Kind7COwn;

OWN_AT(Kind7COwn, move_frames, 0x40);
OWN_AT(Kind7COwn, hum, 0x42);
OWN_AT(Kind7COwn, sounded, 0x43);

/* kind $7D: a spot that takes hold of Aladdin (kind7d.c): its +$13 is its state */
typedef struct Kind7DOwn {
    uint8_t unread;             /* +$0A: (OwnHead's) */
    uint8_t health;             /* +$11: (OwnHead's) */
    uint8_t state;              /* +$13: 0 waiting, 1 holding him, 2 a pause (bit 7 not part of it) */
    uint8_t unused16[13];       /* +$16-$3F */
    uint16_t height;            /* +$40-$41: the height it keeps (its y before the backdrop's offset) */
    uint8_t pause;              /* +$42: frames left in state 2 */
    uint8_t unused43[7];        /* +$43-$49 */
    KeptSpot kept;              /* +$4C-$4F: its place, kept each frame (ActorKeepSpot) */
} Kind7DOwn;

OWN_AT(Kind7DOwn, state, 0x13);
OWN_AT(Kind7DOwn, height, 0x40);
OWN_AT(Kind7DOwn, pause, 0x42);
OWN_AT(Kind7DOwn, kept, 0x4C);

/* kinds $7E and $7F: the circlers, their centre, and the gliders
   (kind7e.c). A circler's angle is +$49 (low) and +$4A (high), its
   centre's record +$4B (low) and +$4C (high): bytes apart, read and written
   through the accessors below. */
typedef struct Kind7EOwn {
    OwnHead head;
    uint8_t down;               /* +$40: 0 it moves against its vertical speed, else with it; kind $7F: +$07 * 16 */
    uint8_t left;               /* +$41: frames left of its glide; a centre: children left to make, less one */
    uint8_t bounce;             /* +$42: frames left of a bounce (the player held on it) */
    uint16_t centre_x __attribute__((packed));      /* +$43-$44: a circler: the x it circles (pixels) */
    uint16_t centre_y __attribute__((packed));      /* +$45-$46: and the y */
    uint8_t stays;              /* +$47: nonzero: never freed out of range (a circler) */
    uint8_t radius;             /* +$48: a circler's distance from its centre; a centre's for its children */
    uint8_t angle_low;          /* +$49: a circler: its direction from the centre, 0-$1FF (low byte) */
    uint8_t centre_high;        /* +$4C: its centre's index in g.actors, high byte */
    uint8_t turn;               /* +$4D: a circler: 0 its angle counts up, 1 down */
    uint8_t glide;              /* +$4E: frames it glides at full speed */
    uint8_t next;               /* +$4F: a centre: the entry of the angles its next child starts at */
    uint8_t angle_high;         /* +$4A */
    uint8_t centre_low;         /* +$4B: its centre's index in g.actors, low byte */
} Kind7EOwn;

OWN_AT(Kind7EOwn, down, 0x40);
OWN_AT(Kind7EOwn, left, 0x41);
OWN_AT(Kind7EOwn, bounce, 0x42);
OWN_AT(Kind7EOwn, centre_x, 0x43);
OWN_AT(Kind7EOwn, centre_y, 0x45);
OWN_AT(Kind7EOwn, stays, 0x47);
OWN_AT(Kind7EOwn, radius, 0x48);
OWN_AT(Kind7EOwn, angle_low, 0x49);
OWN_AT(Kind7EOwn, centre_high, 0x4C);
OWN_AT(Kind7EOwn, turn, 0x4D);
OWN_AT(Kind7EOwn, glide, 0x4E);
OWN_AT(Kind7EOwn, next, 0x4F);
OWN_AT(Kind7EOwn, angle_high, 0x4A);
OWN_AT(Kind7EOwn, centre_low, 0x4B);

/* a circler's direction from its centre (0-$1FF) */
static inline uint16_t k7e_angle(const Kind7EOwn *o) { return (uint16_t)(o->angle_low | o->angle_high << 8); }
static inline void k7e_set_angle(Kind7EOwn *o, uint16_t v) { o->angle_low = (uint8_t)v; o->angle_high = (uint8_t)(v >> 8); }
/* its centre's record, its index in g.actors */
static inline uint16_t k7e_centre(const Kind7EOwn *o) { return (uint16_t)(o->centre_low | o->centre_high << 8); }
static inline void k7e_set_centre(Kind7EOwn *o, uint16_t v) { o->centre_low = (uint8_t)v; o->centre_high = (uint8_t)(v >> 8); }

/* kind $81: the builder of the nine-piece chain (kind81.c) */
typedef struct Kind81Own {
    OwnHead head;
    uint16_t last;              /* +$40-$41: the last child made (its index in g.actors; 0 none) */
    uint8_t count;              /* +$42: children made so far */
} Kind81Own;

OWN_AT(Kind81Own, last, 0x40);
OWN_AT(Kind81Own, count, 0x42);

/* kind $83 (kind83.c) */
typedef struct Kind83Own {
    OwnHead head;
    uint8_t unused40[2];        /* +$40-$41 */
    uint8_t no_child;           /* +$42: nonzero (the late variant): no child at the end */
    uint8_t unused43[2];        /* +$43-$44 */
    uint8_t top_speed;          /* +$45: the most its vertical speed's fraction may reach */
    uint8_t unused46[4];        /* +$46-$49 */
    uint8_t unused4c[4];        /* +$4C-$4F */
    uint8_t line;               /* +$4A: the y (low byte) it goes on until: $C8, or $FF for the late variant */
} Kind83Own;

OWN_AT(Kind83Own, no_child, 0x42);
OWN_AT(Kind83Own, top_speed, 0x45);
OWN_AT(Kind83Own, line, 0x4A);

/* kind $86 (kind86.c): a platform that drops; its +$13 and +$4F are
   ActorHoldPlayer's (own.hold.held_at, own.hold.pause) */
typedef struct Kind86Own {
    OwnHead head;
    uint8_t count;              /* +$40: frames left of each step of its cycle */
    uint8_t unused41[2];        /* +$41-$42 */
    uint16_t home_y __attribute__((packed));        /* +$43-$44: its y pixels as it started: the rise ends above it */
    uint8_t unused45[2];        /* +$45-$46 */
    uint16_t last_y __attribute__((packed));        /* +$47-$48: its y pixels as this frame began */
    uint8_t stood;              /* +$49: nonzero, the player stands on it this frame */
    uint8_t unused4c[4];        /* +$4C-$4F (+$4F: own.hold.pause) */
    uint8_t left;               /* +$4A: the drop's frames left (1: its zone hurt him, the drop ends) */
    uint8_t pair;               /* +$4B: the placed one: its child, as its index in g.actors (0 none) */
} Kind86Own;

OWN_AT(Kind86Own, count, 0x40);
OWN_AT(Kind86Own, home_y, 0x43);
OWN_AT(Kind86Own, last_y, 0x47);
OWN_AT(Kind86Own, stood, 0x49);
OWN_AT(Kind86Own, left, 0x4A);
OWN_AT(Kind86Own, pair, 0x4B);

/* kind $8A: a pad Aladdin lands on (kind8a.c) */
typedef struct Kind8AOwn {
    OwnHead head;
    uint8_t rest;               /* +$40: frames before it can be landed on again */
    uint8_t pressed;            /* +$41: frames it shows pressed; at 1 it rises again */
} Kind8AOwn;

OWN_AT(Kind8AOwn, rest, 0x40);
OWN_AT(Kind8AOwn, pressed, 0x41);

/* kinds $8D and $8E (kind8d.c) */
typedef struct Kind8DOwn {
    OwnHead head;
    uint8_t count;              /* +$40: kind $8D: circles left, then frames left of its flight off; kind $8E: frames left */
    uint8_t copies;             /* +$41: kind $8E: copies left to make (its spawner sets it) */
} Kind8DOwn;

OWN_AT(Kind8DOwn, count, 0x40);
OWN_AT(Kind8DOwn, copies, 0x41);

/* kinds $8F and $94 (kind_8f_94.c) */
typedef struct Kind8FOwn {
    OwnHead head;
    uint8_t frames;             /* +$40: $8F: frames left of its crossing; $94: the count it last acted on */
    uint8_t spark_x;            /* +$41: $94: the next spark's x pixels (low byte) */
    uint8_t spark_y;            /* +$42: its y pixels (low byte) */
} Kind8FOwn;

OWN_AT(Kind8FOwn, frames, 0x40);
OWN_AT(Kind8FOwn, spark_x, 0x41);
OWN_AT(Kind8FOwn, spark_y, 0x42);

/* kind $90 (kind90.c) */
typedef struct Kind90Own {
    OwnHead head;
    uint8_t flights;            /* +$40: flights left in this step */
    uint8_t steps;              /* +$41: steps left */
} Kind90Own;

OWN_AT(Kind90Own, flights, 0x40);
OWN_AT(Kind90Own, steps, 0x41);

/* kind $98, the boss that flies across the top of the screen (kind98.c):
   head.health its hits left; its +$49 is ActorBobY's (own.bob.rising) */
typedef struct Kind98Own {
    OwnHead head;
    uint8_t frames;             /* +$40: frames left of a wait */
    uint8_t unused41;           /* +$41 */
    uint8_t steps;              /* +$42: frames left of a move; throws left (the $07 of each kind $A5) */
    uint8_t unused43;           /* +$43 */
    uint8_t left;               /* +$44: 0 it flies right across next, else left */
    uint8_t unused45;           /* +$45 */
    uint8_t hit;                /* +$46: nonzero while hit: its wait does not hurt or turn shots */
    uint8_t unused47;           /* +$47 */
    uint8_t turns;              /* +$48: nonzero: the next turn at the left edge spawns kind $23 */
} Kind98Own;

OWN_AT(Kind98Own, frames, 0x40);
OWN_AT(Kind98Own, steps, 0x42);
OWN_AT(Kind98Own, left, 0x44);
OWN_AT(Kind98Own, hit, 0x46);
OWN_AT(Kind98Own, turns, 0x48);

/* kind $9A (kind9a.c) */
typedef struct Kind9AOwn {
    OwnHead head;
    uint8_t pairs;              /* +$40: pairs of children left to make */
    uint8_t bounces;            /* +$41: nonzero once burst: Aladdin bounces off it */
} Kind9AOwn;

OWN_AT(Kind9AOwn, pairs, 0x40);
OWN_AT(Kind9AOwn, bounces, 0x41);

/* kind $A0, a ledge that falls while Aladdin stands on it (kinda0.c); its
   +$13 is ActorHoldPlayer's own.hold.held_at */
typedef struct KindA0Own {
    OwnHead head;
    uint8_t on;                 /* +$40: the fall: nonzero while Aladdin stands on it */
    uint8_t frames;             /* +$41: the shake's frames left */
} KindA0Own;

OWN_AT(KindA0Own, on, 0x40);
OWN_AT(KindA0Own, frames, 0x41);

/* kinds $A1-$A6 (kind_a1_a6.c) */
typedef struct KindA1Own {
    OwnHead head;
    uint8_t long_taken;         /* +$40: set once it has taken the long bounce */
    uint8_t hits;               /* +$41: counted up each time Aladdin comes down on it */
} KindA1Own;

OWN_AT(KindA1Own, long_taken, 0x40);
OWN_AT(KindA1Own, hits, 0x41);

/* kind $A4 (kinda4.c) */
typedef struct KindA4Own {
    OwnHead head;
    uint8_t count;              /* +$40: way 4: frames of its flight */
    uint8_t left;               /* +$41: frames left of a step; way 2's shake: its entry (bit 7 set past 0: the shake ends) */
} KindA4Own;

OWN_AT(KindA4Own, count, 0x40);
OWN_AT(KindA4Own, left, 0x41);

/* kind $A7 (kinda7.c) */
typedef struct KindA7Own {
    OwnHead head;
    uint8_t fade;               /* +$40: the fade's step: -$20 up to 8 (a signed byte, kept as the original's byte) */
    uint8_t unused41;           /* +$41 */
    uint16_t top;               /* +$42-$43: a $07 figure: the y it rises to */
} KindA7Own;

OWN_AT(KindA7Own, fade, 0x40);
OWN_AT(KindA7Own, top, 0x42);

/* ---- the union ---- */

typedef union ActorOwn {
    uint8_t raw[32];            /* the bytes by place, for the developer tools only (system/state.h, actor_own_raw) */
    OwnHead head;               /* what every kind has: the shared routines' (actor_end.c, player_touch.c, shot_hit.c) */
    BobOwn bob;                 /* ActorBobY's */
    KnockedOwn knocked;         /* ActorKnockedAway's */
    FlagOwn flag;               /* ActorFlagOnce's */
    RingOwn ring;               /* ActorSpawnRing's */
    KeeperOwn keeper;           /* ActorEndFarWithChildren's */
    FrameKeptOwn frame_kept;    /* ActorYByFrame's and ActorYByFrame47's */
    SpotOwn spot;               /* ActorKeepSpot's */
    PointMoveOwn point;         /* the point moves' */
    CarryOwn carry;             /* the carriers' */
    HoldOwn hold;               /* ActorHoldPlayer's */
    ShotOwn shot;               /* a thrown shot's */
    FigureOwn figure;           /* the story's figures' */
    PlayerOwn player;           /* Aladdin's, on foot */
    CarpetOwn carpet;           /* Aladdin's, on the carpet */
    GroundMarkOwn ground_mark;  /* the mark under his feet */
    GuardOwn guard;             /* the guard's (kind $08) */
    CircleWipeOwn wipe;         /* ActorCircleWipeStep's */
    Kind69Own k69;
    BriefOwn brief;             /* kinds $11 and $13 */
    Kind72Own k72;
    Kind9BOwn k9b;
    ContinueChoiceOwn continue_choice;
    ChainOwn chain;             /* the nine-piece chain's (kinds $73-$75) */
    KindA2Own ka2;
    Kind88Own k88;
    CourseOwn course;           /* kind $47's, the course platforms' */
    Kind87Own k87;
    Kind8BOwn k8b;
    Kind8COwn k8c;
    Kind20Own k20;              /* kind $20, the guard */
    Kind21Own k21;
    Kind27Own k27;
    Kind28Own k28;
    Kind2AOwn k2a;
    Kind2BOwn k2b;              /* kind $2B, the walker */
    Kind2BFallerOwn k2b_faller; /* kind $2B, the faller */
    Kind2BPartnerOwn k2b_partner;   /* the faller's partner, as it reads it */
    Kind2COwn k2c;
    Kind2DOwn k2d;
    Kind2EOwn k2e;
    Kind2FOwn k2f;
    Kind30Own k30;              /* the pickups */
    Kind31Own k31;
    Kind33Own k33;              /* the swinging platform */
    Kind34Own k34;
    Kind35Own k35;
    Kind3AOwn k3a;
    Kind3BOwn k3b;
    Kind3COwn k3c;
    Kind3DOwn k3d;              /* the riding thing (its keeper: keeper) */
    Kind3EOwn k3e;
    Kind3FOwn k3f;
    PairOwn pair;               /* the carrier pair's: kinds $97, $38, $53 (carrier_pair.c) */
    Kind38Own k38;              /* (its pair's bytes: pair) */
    Kind53Own k53;              /* (its pair's bytes: pair) */
    Kind41Own k41;
    Kind42Own k42;
    Kind43Own k43;
    Kind44Own k44;
    Kind46Own k46;              /* and kind $62 */
    Kind4BOwn k4b;
    LeadOwn lead;               /* the record a kind $4B figure sticks to */
    Kind4COwn k4c;
    Kind4DOwn k4d;
    Kind4EOwn k4e;
    Kind4FOwn k4f;
    Kind50Own k50;
    Kind51Own k51;
    Kind52Own k52;
    Kind54Own k54;              /* kinds $54 and $55 */
    Kind56Own k56;
    Kind57Own k57;
    Kind58Own k58;
    Kind59Own k59;
    Kind5BOwn k5b;
    Kind5COwn k5c;
    Kind5DOwn k5d;              /* kind $5D (and the rise of $8B, $8C) */
    Kind5EOwn k5e;
    Kind5FOwn k5f;
    Kind61Own k61;              /* kinds $61 and $64's */
    Kind63Own k63;
    Kind65Own k65;
    Kind66Own k66;
    Kind67Own k67;
    Kind68Own k68;
    Kind6BOwn k6b;
    Kind6DOwn k6d;
    Kind6EOwn k6e;
    Kind70Own k70;
    Kind71Own k71;
    Kind76Own k76;
    Kind77Own k77;
    Kind79Own k79;
    Kind7COwn k7c;
    Kind7DOwn k7d;
    Kind7EOwn k7e;              /* kinds $7E and $7F's */
    Kind81Own k81;
    Kind83Own k83;
    Kind86Own k86;
    Kind8AOwn k8a;
    Kind8DOwn k8d;              /* kinds $8D and $8E's */
    Kind8FOwn k8f;              /* kinds $8F and $94's */
    Kind90Own k90;
    Kind98Own k98;
    Kind9AOwn k9a;
    KindA0Own ka0;
    KindA1Own ka1;              /* kinds $A1-$A6's */
    KindA4Own ka4;
    KindA7Own ka7;
} ActorOwn;

_Static_assert(sizeof(ActorOwn) == 32, "the own bytes are 32");

#endif
