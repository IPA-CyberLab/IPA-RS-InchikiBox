#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
#include "clearframes.h"
static _Noreturn void fail(const char *why, u64 value) {
    say(why);
    hex(value);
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
    list.view = list.n = list.a = 0;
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
    clear_frames();
    frames->views[owner][0].painting = 1;
    frames->views[owner][0].w = Width;
    frames->views[owner][0].h = Height;
    change_region(&frames->views[owner][0].clip, 0, 0, Width, Height, 1);
    change_region(&frames->views[owner][0].clip, 2, 1, Width - 2, Height - 1, 0);
    frames->views[owner][0].bounds = describe_region(&frames->views[owner][0].clip);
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
// The letter occupies columns 0 and 1. The text clip removes
// column 0. A second clip excludes the right half of the text and
// part of the background. Neither clip changes the sibling surface.
static void bounded(unsigned owner) {
    clear_frames();
    PaintArea *a = &frames->views[owner][0];
    a->painting = 1;
    a->w = Width;
    a->h = Height;
    change_region(&a->clip, 0, 0, 9, 2, 1);
    a->bounds = describe_region(&a->clip);
    item = (Message){.op = BoundedText,
                     .a = 1,
                     .c = 0xabcdef,
                     .value = (2ul << 32) | 0x314253,
                     .n = 4 + TextClipBytes,
                     .data = {'A', 0, 'A', 0, 1, 0, 0, 0, 12, 0, 3, 0}};
    list = (Message){0};
    CHECK(append_draw(&list, &item));
    unsigned length = list.n;
    for (unsigned n = 0; n < length; n++) {
        list.n = n;
        CHECK(!draw_cost(&list));
    }
    list.n = length;
    u8 *tail = list.data + DrawHeader + 4;
    for (unsigned i = 0; i < 4; i++) {
        unsigned value = little16(tail + 2 * i);
        encode(tail + 2 * i, 2, i < 2 ? 0xffff : 0);
        CHECK(!draw_cost(&list));
        encode(tail + 2 * i, 2, value);
    }
    for (unsigned n = 0; n <= TextClipBytes; n++) {
        list.n = DrawHeader + n;
        encode(list.data + 2, 2, n);
        CHECK(!draw_cost(&list));
    }
    list.n = length;
    encode(list.data + 2, 2, item.n);
    CHECK(draw_cost(&list) == item.n + 1);
    replay(owner, &list);
    for (unsigned y = 0; y < 16; y++)
        for (unsigned x = 0; x < 18; x++) {
            u32 want = x == 2 && !y ? 0xabcdef : x >= 2 && x < 9 && y < 2 ? 0x314253 : 0;
            CHECK(decode(pixel_at(frames->painted, owner * Width + x, y), 3) == want);
            CHECK(!decode(pixel_at(frames->painted, (owner ^ 1) * Width + x, y), 3));
        }
}
// A 64-pixel cell costs 16 times the text work. Clipping and styles
// are decoded by the broker without consulting the worker's font table.
static void scaled_text(unsigned owner) {
    clear_frames();
    PaintArea *area = &frames->views[owner][0];
    area->painting = 1;
    area->w = Width;
    area->h = Height;
    change_region(&area->clip, 0, 0, 21, 59, 1);
    area->bounds = describe_region(&area->clip);
    item = (Message){.op = ScaledText,
                     .a = 2,
                     .b = 1,
                     .c = 0x542819,
                     .value = (2ul << 32) | 0x111111,
                     .n = 2 + ScaledTail,
                     .data = {'A', 0, 3, 0, 1, 0, 32, 0, 59, 0, 64, 64, FontUnderline, 0}};
    list = (Message){0};
    CHECK(append_draw(&list, &item));
    CHECK(draw_cost(&list) == 1 + ScaledTail + 2 * 16);
    u8 *params = list.data + DrawHeader + 2;
    for (unsigned i = 0; i < ScaledTail; i++) {
        unsigned old = params[i];
        params[i] = 255;
        CHECK(!draw_cost(&list));
        params[i] = old;
    }
    for (unsigned i = 0; i < 2; ++i) {
        params[8 + i] = 0;
        CHECK(!draw_cost(&list));
        params[8 + i] = 64;
    }
    for (unsigned i = 0; i <= ScaledTail; ++i) {
        list.n = DrawHeader + i;
        encode(list.data + 2, 2, i);
        CHECK(!draw_cost(&list));
    }
    list.n = DrawHeader + item.n;
    encode(list.data + 2, 2, item.n);
    CHECK(draw_cost(&list) == 1 + ScaledTail + 32);
    replay(owner, &list);
    for (unsigned y = 0; y < 64; ++y)
        for (unsigned x = 0; x < 36; ++x) {
            int covered = x >= 5 && x < 21 && y >= 2 && y < 59;
            int ink = (y <= 4 && x < 10) || y == 57;
            u32 value = !covered ? 0 : ink ? 0x542819 : 0x111111;
            CHECK(decode(pixel_at(frames->painted, owner * Width + x, y), 3) == value);
            CHECK(!decode(pixel_at(frames->painted, (owner ^ 1) * Width + x, y), 3));
        }
}
// The same test font exercises narrow, wide and unchanged cells. A
// normal PaintText record must keep the original bitmap advance.
static void proportional(unsigned owner) {
    static const u8 cells[8 + 3 * FontRecord] = {
        'I',
        'B',
        'F',
        '1',
        3,
        [8] = 'A',
        [12] = 8,
        [14] = 1,
        [8 + FontRecord] = 'I',
        [12 + FontRecord] = 8,
        [14 + FontRecord] = 0x18,
        [8 + 2 * FontRecord] = 'W',
        [12 + 2 * FontRecord] = 8,
        [14 + 2 * FontRecord] = 0x81,
    };
    font_data = cells;
    font_length = sizeof cells;
    validate_font();
    clear_frames();
    PaintArea *a = &frames->views[owner][0];
    a->painting = 1;
    a->w = Width;
    a->h = Height;
    change_region(&a->clip, 0, 0, 30, 2, 1);
    a->bounds = describe_region(&a->clip);
    item = (Message){
        .op = EditText, .c = 0xff, .value = 1ul << 32, .n = 6, .data = {'I', 0, 'W', 0, 'A', 0}};
    unsigned width;
    CHECK(layout_font_string(&item, 0, &width, standard_scale) == 3 && width == 26);
    list = (Message){0};
    CHECK(append_draw(&list, &item) && draw_cost(&list) == 7);
    encode(list.data, 2, EditText + 1);
    CHECK(!draw_cost(&list));
    encode(list.data, 2, EditText);
    replay(owner, &list);
    item.op = PaintText;
    item.b = 1;
    CHECK(layout_font_string(&item, 0, &width, standard_scale) == 3 && width == 24);
    draw(owner, &item);
    for (unsigned x = 0; x < 30; x++) {
        int row0 = x == 1 || x == 2 || x == 7 || x == 14 || x == 18;
        int row1 = x == 3 || x == 4 || x == 8 || x == 15 || x == 16;
        CHECK(decode(pixel_at(frames->painted, owner * Width + x, 0), 3) == 255u * row0);
        CHECK(decode(pixel_at(frames->painted, owner * Width + x, 1), 3) == 255u * row1);
        CHECK(!decode(pixel_at(frames->painted, (owner ^ 1) * Width + x, 0), 3));
    }
    for (unsigned pitch = 4; pitch <= 14; pitch++) {
        EditInk ink = {0, 8, pitch};
        for (unsigned bits = 1; bits < 256; bits++) {
            unsigned result = edit_bits(ink, bits);
            CHECK(result && result < (1u << pitch));
        }
    }
    font_data = font;
    font_length = sizeof font;
}
static void raster(unsigned owner) {
    clear_frames();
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
// A child's logical x=3 maps to the first physical pixel. A hole and
// three clipped sides must survive batching and separate outstanding DCs.
static void subviews(unsigned owner) {
    clear_frames();
    PaintArea *child = display_area(owner, ChildLimit);
    u64 clip = pack_region(3, 1, 42, 19);
    CHECK(!valid_area(-4, 0, 42, 19, clip, Width, Height));
    CHECK(!valid_area(-3, -2, 42, 19, clip, Width, Height));
    CHECK(!valid_area(0, 0, 41, 19, clip, Width, Height));
    CHECK(!valid_area(0, 0, 42, 18, clip, Width, Height));
    CHECK(!valid_area(Width - 41, 0, 42, 19, clip, Width, Height));
    CHECK(!valid_area(0, Height - 18, 42, 19, clip, Width, Height));
    CHECK(!valid_area(0x7fffffff, -1, 42, 19, clip, Width, Height));
    CHECK(!valid_area((int)0x80000000u, 0, 42, 19, clip, Width, Height));
    CHECK(!valid_area(0, 0, 42, 19, clip | (1ul << 48), Width, Height));
    CHECK(!valid_area(0, 0, 42, 19, pack_region(3, 1, 3, 17), Width, Height));
    CHECK(valid_area(-3, -1, 42, 19, clip, Width, Height));
    Message m = {.op = AddUpdate, .view = ChildLimit, .a = -1, .b = -1, .c = 99, .value = 55};
    CHECK(!adjust_region(owner, child, &m));
    m.value |= 48ul << 32 | 32ul << 48;
    draw(owner, &m);
    CHECK(m.value == ((2ul << 48) | pack_region(0, 0, 48, 32)));
    m = (Message){.op = SubtractUpdate,
                  .view = ChildLimit,
                  .a = 5,
                  .b = 7,
                  .c = 8,
                  .value = 11ul | 48ul << 32 | 32ul << 48};
    draw(owner, &m);
    CHECK((m.value >> 48) == 3);
    m = (Message){.op = StartClip,
                  .view = ChildLimit,
                  .a = 48u << 4 | 32u << 16,
                  .b = -3,
                  .c = -1,
                  .value = clip};
    draw(owner, &m);
    CHECK((m.value >> 48) == 3 && (m.value & RegionMask) == clip && !clip_begin(owner, child, &m));
    CHECK(!(describe_region(&child->update) & RegionMask));
    m = (Message){.op = StartClip,
                  .view = 1,
                  .a = DirectDC | 32u << 4 | 20u << 16,
                  .b = Width - 32,
                  .c = Height - 20,
                  .value = pack_region(0, 0, 32, 20)};
    draw(owner, &m);
    CHECK(frames->open_views[owner] == (1ul << ChildLimit | 2));
    Message fill = {
        .op = Rectangle, .a = -100, .b = -100, .c = 999, .value = (1000ul << 32) | 0x214365};
    list = (Message){.view = ChildLimit};
    CHECK(append_draw(&list, &fill));
    replay(owner, &list);
    fill.view = 1;
    fill.value = (1000ul << 32) | 0x552277;
    draw(owner, &fill);
    for (unsigned y = 0; y < Height; y++)
        for (unsigned x = 0; x < Width; x++) {
            int hole = x >= 2 && x < 5 && y >= 6 && y < 10;
            u32 expected = x < 39 && y < 18 && !hole             ? 0x214365
                           : x >= Width - 32 && y >= Height - 20 ? 0x552277
                                                                 : 0;
            CHECK(decode(pixel_at(frames->painted, owner * Width + x, y), 3) == expected);
            CHECK(!decode(pixel_at(frames->painted, (owner ^ 1) * Width + x, y), 3));
        }
    Message b = {.op = BlitRead, .view = ChildLimit + 1, .c = 1 | 1u << 16, .n = 3};
    CHECK(!raster_packet(owner, &b));
    b.view = ChildLimit;
    CHECK(!raster_packet(owner, &b));
    b.a = 3;
    b.b = 1;
    CHECK(raster_packet(owner, &b) && decode(b.data, 3) == 0x654321);
    m = (Message){.op = StopClip, .view = ChildLimit};
    draw(owner, &m);
    CHECK(frames->open_views[owner] == 2 && !raster_packet(owner, &b));
    m.view = 1;
    draw(owner, &m);
    CHECK(!frames->open_views[owner]);
}
void boot(void) {
    font_data = font;
    font_length = sizeof font;
    validate_font();
    frames = &screen;
    malformed();
    for (wide_screen = 0; wide_screen <= 1; wide_screen++) {
        setup_planes(Tiles);
        CHECK(frames->pixel_bytes == 2 * RgbLength);
        exercise(0);
        exercise(1);
        bounded(0);
        bounded(1);
        scaled_text(0);
        scaled_text(1);
        proportional(0);
        proportional(1);
        raster(0);
        raster(1);
        subviews(0);
        subviews(1);
    }
    quit(0);
}
