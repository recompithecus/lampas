#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data/store.h"

static void die(const char *why)
{
    fprintf(stderr, "game.dat: %s\n", why);
    exit(1);
}

void store_raw(Store *s, void *p, size_t n)
{
    if (!n)
        return;
    if (s->saving) {
        if (s->len + n > s->cap) {
            s->cap = (s->len + n) * 2;
            s->bytes = realloc(s->bytes, s->cap);
            if (!s->bytes)
                die("no memory");
        }
        memcpy(s->bytes + s->len, p, n);
    } else {
        if (n > s->cap - s->len)
            die("a section is short: extract it again");
        memcpy(p, s->bytes + s->len, n);
    }
    s->len += n;
}

void store_list(Store *s, void *p_to_array, size_t elem, uint32_t *count)
{
    void *array;

    STORE(s, *count);
    memcpy(&array, p_to_array, sizeof array);
    if (!s->saving) {
        if (*count > (s->cap - s->len) / elem)
            die("a section is short: extract it again");
        array = malloc(*count ? *count * elem : 1);
        if (!array)
            die("no memory");
        memcpy(p_to_array, &array, sizeof array);
    }
    store_raw(s, array, *count * elem);
}
