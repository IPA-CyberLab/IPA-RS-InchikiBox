#include "../../src/peicons.h"
// Standalone, one-pixel resource image with a numeric group and image.
// The source callback asserts bounds on each individual fetch.
static void reset_icon(void) {
    reset();
    u8 *nt = data + 64, *r = data + 512;
    encode(nt + 22, 2, 0x2022);
    encode(nt + 144, 8, 0);
    encode(nt + 152, 4, 4096);
    encode(nt + 156, 4, 228);
    encode(nt + 264 + 36, 4, 0x40000040);
    memset(r, 0, 512);
    r[14] = 2;
    r[16] = 3;
    encode(r + 20, 4, ResourceFlag | 32);
    r[24] = 14;
    encode(r + 28, 4, ResourceFlag | 56);
    for (unsigned i = 0; i < 2; ++i) {
        u8 *kind = r + 32 + i * 24, *lang = r + 80 + i * 24;
        kind[14] = lang[14] = 1;
        kind[16] = 21 + i;
        encode(kind + 20, 4, ResourceFlag | (80 + 24 * i));
        encode(lang + 16, 4, 0x411);
        encode(lang + 20, 4, 128 + i * 16);
    }
    encode(r + 128, 4, 4096 + 160);
    r[132] = 48;
    encode(r + 144, 4, 4096 + 208);
    r[148] = 20;
    r[160] = 40;
    r[164] = 1;
    r[168] = 2;
    r[172] = 1;
    r[174] = 32;
    r[210] = r[212] = r[214] = r[215] = r[218] = 1;
    r[220] = 32;
    r[222] = 48;
    r[226] = 21;
}
static void check_icon_file(void) {
    LinkInput input = {.source = data, .read = read_at};
    reset_icon();
    CHECK(icon_resource_file(&input, sizeof data));
    CHECK(!icon_resource_file(&input, sizeof data - 1));
    static const struct {
        unsigned offset, value;
    } changes[] = {{64 + 40, 4096},
                   {64 + 144, 4096},
                   {64 + 156, 227},
                   {64 + 264 + 36, 0x60000040},
                   {512 + 28, ResourceFlag | 32},
                   {512 + 14, 33},
                   {512 + 100, 0xfffffffcu},
                   {512 + 120, 0x409},
                   {512 + 128, 4096 + 140},
                   {512 + 144, 4096 + 192},
                   {512 + 132, 49},
                   {512 + 168, 1},
                   {512 + 176, 3},
                   {512 + 222, 47},
                   {512 + 226, 77}};
    for (unsigned i = 0; i < sizeof changes / sizeof *changes; ++i) {
        reset_icon();
        encode(data + changes[i].offset, 4, changes[i].value);
        CHECK(!icon_resource_file(&input, sizeof data));
    }
}
