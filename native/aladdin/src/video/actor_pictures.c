/*
 * actor_pictures.c: an actor's new picture written to its sprite tiles when
 * its animation changes it (the record's video/actor_pictures.c).
 */
#include <stdio.h>

#include "actor/actor.h"
#include "data/video_tables.h"
#include "system/state.h"
#include "video/loaded_graphics.h"
#include "video/video.h"

#define PICTURE_PARTS_MAX 16     /* the most parts a picture has (the original's queue held 16 records) */

/* a part's bytes: the cartridge's, or the loaded graphics; NULL (reported)
   when neither */
static const uint8_t *part_bytes(const PicturePart *p)
{
    if (p->source.from == FROM_CART)
        return upload_cart_bytes(p->source);
    if (p->source.from == FROM_UNPACKED)
        return video_graphics_at(p->source.at, p->bytes);
    fprintf(stderr, "video: a picture part of %u bytes at %04X has no source; left out\n", p->bytes, p->source.at);
    return NULL;
}

/* a part to the look's sprite tiles from `tile` on: whole tiles only (a part that is not is reported once and left out) */
static void part_put(const Actor *a, int tile, const uint8_t *from, uint16_t bytes)
{
    if (bytes % 32u) {
        static int told;

        if (!told++)
            fprintf(stderr, "video: kind $%02X's picture part of %u bytes is not whole tiles; left out\n", a->kind, bytes);
        return;
    }
    video_sprite_tiles_put(a->look, tile, from, bytes / 32u);
}

/*
 * @routine 81:94A4 ActorPictureQueue
 * WHAT IT DOES: When the actor's picture has changed, writes it to its
 * sprite tiles.
 * HOW: The picture against the one last sent (+$28); a new one is kept and,
 * from the actor's picture list, its parts written: the first to the
 * look's first tile, each after it where the list puts it from the one
 * before. The original queued them for its NMI at the frame's end (the
 * queue at $085A); they go at once here, held to the update's end with the
 * rest (between.h). ActorPictureQueueNew (81:94AA) and
 * ActorPictureQueueParts (81:94B3) are its second half, here inline.
 */
void ActorPictureQueue(Actor *a)
{
    PicturePart parts[PICTURE_PARTS_MAX];
    unsigned n;
    int tile = 0;

    if (a->picture == a->redraw)
        return;
    a->redraw = a->picture;
    n = picture_parts(a->own_pictures, a->picture, parts, PICTURE_PARTS_MAX);
    for (unsigned i = 0; i < n; i++) {
        const uint8_t *from;

        tile += parts[i].tiles_on;
        if ((from = part_bytes(&parts[i])) != NULL)
            part_put(a, tile, from, parts[i].bytes);
    }
}

/*
 * @routine 81:9527 ActorPictureSendFromKind
 * WHAT IT DOES: As ActorPictureSend, for an actor whose graphics were
 * unpacked for its kind: when it shows its own picture (bit 6 of its flags)
 * and the picture has changed, writes the picture's graphics, each part's
 * source its list word as an offset in its kind's graphics
 * (g.kind_gfx_set).
 */
void ActorPictureSendFromKind(Actor *a)
{
    PicturePart parts[PICTURE_PARTS_MAX];
    unsigned n;
    int tile = 0;

    if (!(a->flags & 0x40) || a->picture == a->redraw)
        return;
    a->redraw = a->picture;
    n = picture_parts(a->own_pictures, a->picture, parts, PICTURE_PARTS_MAX);
    for (unsigned i = 0; i < n; i++) {
        const uint8_t *from = video_kind_graphics(a->kind, parts[i].address, parts[i].bytes);

        tile += parts[i].tiles_on;
        if (from)
            part_put(a, tile, from, parts[i].bytes);
    }
}

/*
 * @routine 81:949E ActorPictureSend
 * WHAT IT DOES: When the actor shows its own picture (bit 6 of $09) and
 * the picture has changed, writes its graphics to its sprite tiles.
 * HOW: Bit 6 clear: nothing. Else ActorPictureQueue.
 */
void ActorPictureSend(Actor *a)
{
    if (a->flags & 0x40)
        ActorPictureQueue(a);
}
