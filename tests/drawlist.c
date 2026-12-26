#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *why, u64 value) {
    (void)why;
    (void)value;
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static Framebuffer screen;
static Message list, item;
static const u8 font[8 + FontRecord] = {'I', 'B', 'F', '1', 1, 0, 0, 0, 'A', 0, 0, 0, 8, 0, 3};
static void record(void) {
    list.n = list.a = 0;
    item = (Message){
        .op = Rectangle, .a = -5, .b = 0, .c = Width + 3, .value = ((u64)Height << 32) | 0x123456};
    CHECK(append_draw(&list, &item));
    item = (Message){.op = PaintText,
                     .a = 1,
                     .b = 1,
                     .c = 0xabcdef,
                     .value = (1ul << 32),
                     .n = 2,
                     .data = {'A', 0}};
    CHECK(append_draw(&list, &item));
    item.c = 0;
    item.data[0] = 'B';
    CHECK(draw_cost(&list) == 4);
}
static void malformed(void) {
    CHECK(!draw_cost(&list));
    record();
    unsigned length = list.n;
    for (unsigned n = 0; n < length; n++) {
        list.n = n;
        CHECK(!draw_cost(&list));
    }
    list.n = length + 1;
    CHECK(!draw_cost(&list));
    list.n = length;
    list.a++;
    CHECK(!draw_cost(&list));
    record();
    for (unsigned tag = 0; tag <= Key; tag++) {
        list.data[DrawHeader] = tag;
        CHECK((tag == PaintText) == !!draw_cost(&list));
    }
    record();
    for (unsigned i = 0; i < 65536; i++) {
        encode(list.data + DrawHeader + 2, 2, i);
        CHECK((i == 2) == !!draw_cost(&list));
    }
    record();
    list.data[DrawHeader + 20] = 3;
    CHECK(!draw_cost(&list));
    record();
    list.data[DrawHeader + 15] = 1;
    CHECK(!draw_cost(&list));
    record();
    list.data[19] = 1;
    CHECK(!draw_cost(&list));
    list.a = list.n = 0;
    item = (Message){.op = Rectangle};
    for (unsigned i = 0; i < DrawCount; i++)
        CHECK(append_draw(&list, &item));
    CHECK(!append_draw(&list, &item) && draw_cost(&list) == DrawCount);
    list.a = list.n = 0;
    item.op = PaintText;
    item.value = 2ul << 32;
    item.n = 488;
    for (unsigned i = 0; i < 8; i++)
        CHECK(append_draw(&list, &item));
    CHECK(list.n == FileBytes && !append_draw(&list, &item) && draw_cost(&list) == 8 * 489);
}
static void exercise(unsigned owner) {
    memset(frames, 0, sizeof *frames);
    frames->painting[owner] = 1;
    change_region(&frames->clip[owner], 0, 0, Width, Height, 1);
    change_region(&frames->clip[owner], 2, 1, Width - 2, Height - 1, 0);
    frames->bounds[owner] = describe_region(&frames->clip[owner]);
    record();
    replay(owner, &list);
    CHECK(list.n == 0 && list.value == 2);
    for (unsigned y = 0; y < Height; y++)
        for (unsigned x = 0; x < Width; x++) {
            const u8 *p = pixel_at(frames->painted, owner * Width + x, y);
            u32 want = (x == 1 && y == 1)                                    ? 0xabcdef
                       : x >= 2 && x < Width - 2 && y >= 1 && y < Height - 1 ? 0
                                                                             : 0x123456;
            CHECK(decode(p, 3) == want);
            CHECK(!decode(pixel_at(frames->painted, (owner ^ 1) * Width + x, y), 3));
            CHECK(!decode(pixel_at(frames->visible, owner * Width + x, y), 3));
        }
}
static void raster(unsigned owner) {
    memset(frames, 0, sizeof *frames);
    Message blt = {.op = BlitWrite,
                   .a = Width - 1,
                   .b = Height - 1,
                   .c = 1 | (1u << 16),
                   .n = 3,
                   .value = 0xcc,
                   .data = {9, 13, 71}};
    u8 *last = pixel_at(frames->painted, owner * Width + Width - 1, Height - 1);
    u8 *peer = pixel_at(frames->painted, (owner ^ 1) * Width, 0);
    encode(peer, 3, 0xabcdef);
    for (unsigned pass = 0; pass < 2; pass++) {
        blt.op = pass ? BlitRead : BlitWrite;
        blt.value = pass ? 0 : 0xcc;
        const unsigned bad[] = {Width, Width + 1, 2 * Width, ~0u};
        for (unsigned i = 0; i < 4; i++) {
            Message m = blt;
            m.a = bad[i];
            CHECK(!raster_packet(owner, &m));
            m.a = blt.a;
            m.b = bad[i];
            CHECK(!raster_packet(owner, &m));
        }
        Message m = blt;
        m.n = 4;
        CHECK(!raster_packet(owner, &m));
        m.n = 6;
        m.c++;
        CHECK(!raster_packet(owner, &m));
        m.a = m.b = 0;
        m.c = Width | (Height << 16);
        m.n = Width * Height * 3;
        CHECK(!raster_packet(owner, &m));
        m = blt;
        m.value |= 1ul << 32;
        CHECK(!raster_packet(owner, &m) && !raster_packet(Clients, &blt));
        CHECK(!decode(last, 3) && decode(peer, 3) == 0xabcdef);
    }
    Message copy = {.op = BlitWithin, .c = 1 | (1u << 16), .value = ((u64)Width << 32) | 0xcc};
    CHECK(!raster_packet(owner, &copy));
    blt.op = BlitWrite;
    blt.value = 0xcc;
    CHECK(raster_packet(owner, &blt) && !blt.n && blt.value == 1);
    CHECK(decode(last, 3) == 0x090d47);
    blt.op = BlitRead;
    blt.value = 0;
    blt.n = 3;
    memset(blt.data, 0, 3);
    CHECK(raster_packet(owner, &blt) && blt.n == 3 && decode(blt.data, 3) == 0x470d09);
    CHECK(decode(peer, 3) == 0xabcdef);
}
void boot(void) {
    font_data = font;
    font_length = sizeof font;
    validate_font();
    frames = &screen;
    malformed();
    for (wide_screen = 0; wide_screen <= 1; wide_screen++) {
        exercise(0);
        exercise(1);
        raster(0);
        raster(1);
    }
    quit(0);
}
