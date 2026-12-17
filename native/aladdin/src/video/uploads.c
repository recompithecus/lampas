/*
 * uploads.c: the uploads the cartridge's tables describe, besides the copy
 * tables (vram_copy.c): the value sequences' lists, the text map's parts
 * and the uploads by number. Each table record's places are data/'s
 * (video_art.h).
 */
#include <stdio.h>

#include "data/data.h"
#include "data/video_tables.h"
#include "system/state.h"
#include "video/loaded_graphics.h"
#include "video/video.h"
#include "video/video_internal.h"

#define TEXT_MAP_BYTES (32u * 32u * 2u)     /* the text map's bytes as the tables count them: two a cell */

/* an upload of `bytes` from a source to its places: from the text map its cells, else the source's bytes; left out
   (reported) when they run past the array */
static void source_put(const VideoPlaces *to, UploadSource s, uint32_t bytes)
{
    switch (s.from) {
    case FROM_UNPACKED: {
        const uint8_t *from = video_graphics_at(s.at, bytes);

        if (from) {
            video_places_put(to, from);
            return;
        }
        break;
    }
    case FROM_TEXT_MAP:
        if (s.at + bytes <= TEXT_MAP_BYTES) {
            video_places_put_text(to, s.at);
            return;
        }
        break;
    default: {
        const uint8_t *from = upload_cart_bytes(s);

        if (from)
            video_places_put(to, from);
        return;
    }
    }
    fprintf(stderr, "video: an upload of %u bytes at %04X runs past its source; left out\n", bytes, s.at);
}

/*
 * @routine 80:8899 VramListUpload
 * WHAT IT DOES: When value sequence `slot` has a new word, makes the list of
 * uploads it names (the level's animated tiles).
 * HOW: Its new-word byte cleared; each record of the list in turn, while a
 * record says another follows.
 */
static void list_upload(int slot)
{
    if (!g.vram_list_pending[slot])
        return;
    g.vram_list_pending[slot] = 0;
    for (unsigned i = 0;; i++) {
        VramListRecord r = vram_list_record(g.vram_list[slot], i);

        source_put(&r.to, r.source, r.bytes);
        if (!r.more)
            break;
    }
}

/*
 * @routine 80:8883 VramListsUpload
 * WHAT IT DOES: At the frame's end, makes the lists of the ten value
 * sequences that have a new word, last first, unless they are held this
 * frame (an actor kind's graphics were placed: they wait a frame).
 * HOW: Held while g.uploads_held or the byte before the play field's layer
 * record ($1737) is nonzero. No instruction of the record names $1737 but
 * this read, so it has no field (any write to it would be an indexed one
 * not yet found; listed in the report).
 */
void VramListsUpload(void)
{
    if (g.uploads_held)
        return;
    for (int slot = 9; slot >= 0; slot--)
        list_upload(slot);
}

/*
 * @routine 80:84AA TextBufferPartUpload
 * WHAT IT DOES: Sends part `part` of the text map when it was asked for:
 * its rows to the same rows of the text layer's map.
 */
static void text_part_upload(unsigned part)
{
    TextPart p;

    if (!g.text_parts_pending[part])
        return;
    g.text_parts_pending[part] = 0;
    p = text_part(part);
    if (p.from + (uint32_t)p.bytes <= TEXT_MAP_BYTES)
        video_places_put_text(&p.to, p.from);
}

/*
 * @routine 80:849E TextBufferPartsUpload
 * WHAT IT DOES: At the frame's end, sends whichever of the text map's three
 * parts were asked for, in order.
 */
void TextBufferPartsUpload(void)
{
    for (unsigned part = 0; part < 3; part++)
        text_part_upload(part);
}

/*
 * @routine 80:84E2 VramUploadByNumber
 * WHAT IT DOES: Makes the fixed upload `number` (1-11): from the unpack
 * buffer or the text map, whole map words or the low or high bytes alone
 * (level 7's backdrop picture's frames). The original's callers set the
 * number ($0834) and its NMI made the upload at the frame's end; here the
 * callers make it at once.
 */
void VideoUploadNumbered(uint8_t number)
{
    NumberedUpload u;

    if (number == 0)
        return;                 /* none (the original's 0: no upload) */
    if (number > NUMBERED_UPLOADS) {
        fprintf(stderr, "video: upload number %u is not in the table\n", number);
        return;
    }
    u = numbered_upload(number);
    source_put(&u.to, u.source, u.bytes);
}
