/* main.c: convert IMAGE OUT: game.dat from the cartridge's image (tools/extract_assets.py runs it) */
#include <stdio.h>
#include <stdlib.h>

#include "convert.h"

int main(int argc, char **argv)
{
    static uint8_t image[CART_SIZE];
    uint8_t *data;
    size_t bytes;
    FILE *f;

    if (argc != 3 || !(f = fopen(argv[1], "rb")) || fread(image, 1, CART_SIZE, f) != CART_SIZE) {
        fprintf(stderr, "usage: convert IMAGE OUT (IMAGE: the %u bytes of the cartridge's image)\n", CART_SIZE);
        return 1;
    }
    fclose(f);
    data = aladdin_convert(image, &bytes);
    if (!data)
        return 1;
    if (!(f = fopen(argv[2], "wb")) || fwrite(data, 1, bytes, f) != bytes || fclose(f)) {
        fprintf(stderr, "convert: cannot write %s\n", argv[2]);
        return 1;
    }
    printf("game.dat %zu B\n", bytes);
    return 0;
}
