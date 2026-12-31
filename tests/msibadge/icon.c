// A two-size test image. All pixels and both masks are generated here.
// The dimensions force several regular CFB sectors on each side of a page.
#include "../../src/linux.h"
#include "../../src/encoding.h"
static u8 ico[48000];
static unsigned image(unsigned slot, unsigned side, unsigned offset) {
    unsigned bytes = side * side * 4;
    unsigned mask = side * ((side + 31) / 32) * 4;
    unsigned size = 40 + bytes + mask;
    if (offset > sizeof ico || size > sizeof ico - offset)
        quit(1);
    u8 *item = ico + 6 + 16 * slot;
    item[0] = item[1] = side;
    encode(item + 4, 2, 1);
    encode(item + 6, 2, 32);
    encode(item + 8, 4, size);
    encode(item + 12, 4, offset);
    u8 *dib = ico + offset;
    encode(dib, 4, 40);
    encode(dib + 4, 4, side);
    encode(dib + 8, 4, 2 * side);
    encode(dib + 12, 2, 1);
    encode(dib + 14, 2, 32);
    encode(dib + 20, 4, bytes);
    for (unsigned y = 0; y < side; ++y)
        for (unsigned x = 0; x < side; ++x) {
            unsigned col = 16 * x / side, row = 15 - 16 * y / side;
            unsigned frame = col == 2 || col == 13 || row == 2 || row == 13;
            unsigned line = (row == 6 || row == 9) && col >= 5 && col <= (row == 6 ? 10 : 8);
            unsigned ink = line ? 0xffffd069 : (frame ? 0xffe0f8ff : 0xff105364);
            encode(dib + 40 + 4 * (y * side + x), 4, ink);
        }
    return offset + size;
}
void boot(void) {
    encode(ico + 2, 2, 1);
    encode(ico + 4, 2, 2);
    unsigned total = image(1, 96, image(0, 32, 38));
    quit(call(Write, 1, ico, total) != total);
}
