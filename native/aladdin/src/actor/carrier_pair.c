/*
 * carrier_pair.c: an actor that sends in a pair: a carrier (kind $38) and
 * the thing it holds (kind $53), each knowing the other.
 */
#include "actor/actor_own.h"
#include "video/view.h"

#define CARRIER_KIND 0x38
#define THING_KIND 0x53
#define PAIR_AT 0x44                    /* the spawn point both are placed at */

static uint8_t index_of(const Actor *a) { return (uint8_t)(a - g.actors); }

/* the new record starts at its next turn, facing as the sender, knowing its sender */
static void pair_start(const Actor *sender, Actor *a)
{
    a->state = ACTOR_STATE_NEW;
    a->facing = sender->facing;
    a->flip = sender->facing;
    a->own.pair.sender = index_of(sender);
}

/*
 * @routine 84:A056 CarrierPairSend
 * WHAT IT DOES: Sends in a carrier (kind $38) 40 pixels above the point
 * actors are kept in range of, and a thing it holds (kind $53) at the
 * carrier's spawn point $44 less 4 across and 12 down, both new and facing
 * as the sender, in the two records its own +$4A names (the places
 * ActorFreeListTake gave in g.free_pool: it counts on 1 as the carrier is
 * made); each the other's record in its +$4E (an index in g.actors) and
 * the sender's record in its +$4C, the carrier's in the sender's +$4E; the
 * carrier's $07 the sender's plus one, its +$45, +$46 cleared; the sender's
 * +$41 and +$4B counted up and +$40 = $3C frames before the next.
 */
void CarrierPairSend(Actor *sender)
{
    uint16_t x = pixels(sender->x), y = pixels(sender->y);
    Actor *carrier, *thing;

    /* The pair starts at spawn point $44, $8E across from the range point: 14 pixels past the original's screen edge
       on the sender's side. A wider view shows that place, so there the pair starts view.dx further out, past the
       view's own edge, and flies in (VIEW.md 4.5). The send's trigger is the original's. At 256 x 224 dx is 0. */
    sender->x = with_pixels(sender->x, (uint16_t)((sender->flip & 1) ? g.range_x - view.dx : g.range_x + view.dx));
    sender->y = with_pixels(sender->y, (uint16_t)(g.range_y - 0x28));
    carrier = ActorCreateIn(g.free_pool[sender->own.pair.taken], CARRIER_KIND);
    sender->own.pair.taken++;
    if (carrier) {
        sender->own.pair.other = index_of(carrier);
        carrier->spawn_byte = (uint8_t)(sender->spawn_byte + 1);
        sender->spawn_at = PAIR_AT;
        ActorSpawnPlace(sender, carrier);
        pair_start(sender, carrier);
        carrier->own.pair.let_go = 0;
        carrier->own.pair.hit = 0;
        sender->own.pair.busy++;
        sender->own.pair.timer = 0x3C;
    }
    thing = ActorCreateIn(g.free_pool[sender->own.pair.taken], THING_KIND);
    if (thing) {
        sender->spawn_at = PAIR_AT;
        ActorSpawnPlace(sender, thing);
        thing->x = with_pixels(thing->x, (uint16_t)(pixels(thing->x) - 4));
        thing->y = with_pixels(thing->y, (uint16_t)(pixels(thing->y) + 12));
        pair_start(sender, thing);
        if (carrier) {
            thing->own.pair.other = index_of(carrier);
            carrier->own.pair.other = index_of(thing);
        }
    }
    sender->x = with_pixels(sender->x, x);
    sender->y = with_pixels(sender->y, y);
    sender->own.pair.live++;
}
