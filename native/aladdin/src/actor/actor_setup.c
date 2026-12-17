/*
 * actor_setup.c: an actor started from tables by its own index.
 */
#include "actor/actor_own.h"
#include "data/actor_a_tables.h"

/*
 * @routine 84:8D8F ActorStartBy40
 * WHAT IT DOES: Starts a piece of the chain from its number (+$40):
 * anim_flags 2 and flags $A0, its place along (+$42) from a word table
 * less $0100, its follow step (+$41) from a byte table, and its path's
 * bytes +$46-$49 and +$4C and its +$18 cleared.
 */
void ActorStartBy40(Actor *a)
{
    ChainOwn *c = &a->own.chain;
    uint8_t i = c->number;

    a->anim_flags = 0x02;
    a->flags = 0xA0;
    c->along = (uint16_t)(start_by_40_word(i) - 0x0100);
    c->follow_step = start_by_40_byte(i);
    c->path.each = 0;
    c->path.frames = 0;
    c->path.step = 0;
    c->path.streams = 0;
    c->start_cleared = 0;
}
