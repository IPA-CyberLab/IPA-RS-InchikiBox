#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/encoding.h"
#include "../src/lzx.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__ % 250 + 1);                                                              \
    } while (0)
static Lzx state;
static u8 packet[LzxFrame + 64], result[LzxFrame + 1];
static unsigned cursor;
static void put(unsigned x, unsigned bits) {
    while (bits--) {
        CHECK(cursor / 8 < sizeof packet);
        packet[(cursor / 8) ^ 1] |= ((x >> bits) & 1) << (7 - cursor % 8);
        ++cursor;
    }
}
static void reset(unsigned window) {
    memset(packet, 0, sizeof packet);
    cursor = 0;
    CHECK(lzx_start(&state, window));
}
static unsigned raw(unsigned n, int translate) {
    reset(15);
    put(translate, 1);
    if (translate)
        put(1024, 32);
    put(3, 3);
    put(n, 24);
    put(0, 16 - cursor % 16);
    unsigned at = cursor / 8;
    for (unsigned i = 0; i < 3; i++)
        encode(packet + at + 4 * i, 4, i + 1);
    return at + 12;
}
// A known two-bit pretree assigns 00 to delta zero, 01 to 16, and
// 10 and 11 to the short and long zero runs.
static void lengths(unsigned start, unsigned end, unsigned a, unsigned b) {
    for (unsigned i = 0; i < 20; i++)
        put(i == 0 || (i >= 16 && i <= 18) ? 2 : 0, 4);
    for (unsigned i = start; i < end;) {
        if (i == a || i == b) {
            put(1, 2);
            ++i;
        } else {
            unsigned n = end - i;
            if (a > i && a - i < n)
                n = a - i;
            if (b > i && b - i < n)
                n = b - i;
            if (n >= 20) {
                put(3, 2);
                n = n > 51 ? 51 : n;
                put(n - 20, 5);
            } else if (n >= 4) {
                put(2, 2);
                put(n - 4, 4);
            } else {
                put(0, 2);
                n = 1;
            }
            i += n;
        }
    }
}
static void book(unsigned kind, unsigned n, unsigned first, unsigned second) {
    put(kind, 3);
    put(n, 24);
    if (kind == 2)
        for (unsigned i = 0; i < 8; ++i)
            put(i < 2, 3);
    lengths(0, 256, first, second);
    lengths(256, 544, first, second);
    lengths(0, 249, 0, 248);
}
static unsigned bytes(void) {
    return (cursor + 15) / 16 * 2;
}
static void literals(void) {
    reset(18);
    put(0, 1);
    book(1, 4, 'A', 'B');
    put(6, 4);
    unsigned n = bytes();
    result[4] = 0x77;
    for (unsigned i = 0; i < n; ++i) {
        CHECK(lzx_start(&state, 18));
        CHECK(!lzx_frame(&state, packet, i, result, 4, 1));
    }
    CHECK(lzx_start(&state, 18));
    CHECK(lzx_frame(&state, packet, n, result, 4, 1));
    CHECK(decode(result, 4) == 0x41424241 && result[4] == 0x77 && !state.capacity);
    CHECK(!lzx_frame(&state, packet, n, result, 4, 1));
    CHECK(lzx_start(&state, 18));
    CHECK(!lzx_frame(&state, packet, n + 1, result, 4, 1));
    CHECK(lzx_start(&state, 18));
    CHECK(!lzx_frame(&state, packet, n, result, 3, 1));
}
static void matches(void) {
    reset(18);
    put(0, 1);
    book(1, 258, 'Z', 263);
    put(0, 1);
    put(1, 1);
    put(1, 1);
    CHECK(lzx_frame(&state, packet, bytes(), result, 258, 1));
    for (unsigned i = 0; i < 258; ++i)
        CHECK(result[i] == 'Z');
    reset(18);
    put(0, 1);
    book(2, 16, 'D', 320);
    put(0, 14);
    put(1, 1);
    put(0, 1);
    CHECK(lzx_frame(&state, packet, bytes(), result, 16, 1));
    CHECK(state.recent[0] == 14 && result[15] == 'D');
    reset(18);
    put(0, 1);
    book(1, 2, 'A', 256);
    put(1, 1);
    CHECK(!lzx_frame(&state, packet, bytes(), result, 2, 1));
    reset(21);
    LzxInput r = {.data = packet, .remaining = 8};
    CHECK(lzx_distance(&state, &r, 3) == 1);
    CHECK(lzx_distance(&state, &r, 4) == 2);
    CHECK(lzx_distance(&state, &r, 5) == 4);
    CHECK(lzx_distance(&state, &r, 2) == 1 && state.recent[2] == 4);
    CHECK(lzx_distance(&state, &r, 1) == 2 && state.recent[1] == 1);
    CHECK(lzx_distance(&state, &r, 36) == 262142);
    CHECK(lzx_distance(&state, &r, 49) == 1966078 && !r.bad);
}
static void plain(void) {
    unsigned at = raw(25, 1);
    packet[at + 2] = packet[at + 7] = packet[at + 15] = 0xe8;
    encode(packet + at + 3, 4, 68);
    encode(packet + at + 8, 4, (u32)-3);
    encode(packet + at + 16, 4, 73);
    CHECK(lzx_frame(&state, packet, at + 26, result, 25, 1));
    CHECK(decode(result + 3, 4) == 66 && decode(result + 8, 4) == 1021);
    CHECK(decode(result + 16, 4) == 73 && decode(state.history + 3, 4) == 68);
    CHECK(lzx_start(&state, 15));
    CHECK(!lzx_frame(&state, packet, at + 25, result, 25, 1));
    at = raw(LzxFrame + 3, 0);
    packet[at] = 71;
    CHECK(lzx_frame(&state, packet, at + LzxFrame, result, LzxFrame, 0));
    CHECK(state.left == 3 && result[0] == 71);
    CHECK(lzx_frame(&state, (const u8 *)"abc", 4, result, 3, 1));
    CHECK(decode(result, 3) == 0x636261);
    at = raw(2, 0);
    encode(packet + at - 8, 4, 0);
    CHECK(!lzx_frame(&state, packet, at + 2, result, 2, 1));
}
static void alphabets(void) {
    reset(18);
    LzxCode t;
    u8 long_lengths[17];
    for (unsigned i = 0; i < 16; i++)
        long_lengths[i] = i + 1;
    long_lengths[16] = 16;
    CHECK(lzx_code(&t, long_lengths, 17, 0));
    put(0x7ff, 11);
    put(0xf, 4);
    put(0, 1);
    put(0xffff, 16);
    LzxInput r = {.data = packet, .remaining = bytes()};
    CHECK(lzx_read_code(&r, &t) == 15 && lzx_read_code(&r, &t) == 16 && !r.bad);
    lzx_read_code(&r, &t);
    CHECK(r.bad);
    for (unsigned bad = 0; bad <= 1; ++bad) {
        reset(18);
        // One-bit alphabet with op 19 and delta 16.
        for (unsigned i = 0; i < 20; ++i)
            put(i == 16 || i == 19, 4);
        put(1, 1);
        put(1, 1);
        put(bad, 1);
        u8 lengths[6] = {0, 2, 3, 4, 5, 6};
        r = (LzxInput){.data = packet, .remaining = bytes()};
        CHECK(lzx_lengths(&r, lengths, 5) == !bad);
        if (!bad)
            for (unsigned i = 0; i < 5; i++)
                CHECK(lengths[i] == 1);
        r = (LzxInput){.data = packet, .remaining = bytes()};
        CHECK(!lzx_lengths(&r, lengths, 4) && lengths[5] == 6);
    }
}
static void history_wrap(void) {
    reset(18);
    put(0, 1);
    book(1, (1 << 18) + 2, 'P', 256);
    // A full window of literals followed by a match with distance one
    // crossing both the frame and the ring boundary.
    for (unsigned frame = 0; frame < 8; ++frame) {
        for (unsigned i = 0; i < LzxFrame; ++i)
            put(0, 1);
        CHECK(lzx_frame(&state, packet, bytes(), result, LzxFrame, 0));
        CHECK(result[0] == 'P' && result[LzxFrame - 1] == 'P');
        memset(packet, 0, sizeof packet);
        cursor = 0;
    }
    put(1, 1);
    CHECK(lzx_frame(&state, packet, bytes(), result, 2, 1));
    CHECK(result[0] == 'P' && result[1] == 'P');
}
void boot(void) {
    alphabets();
    history_wrap();
    CHECK(!lzx_start(&state, 14) && !lzx_start(&state, 22));
    for (unsigned i = 15; i <= 21; ++i)
        CHECK(lzx_start(&state, i) && state.capacity == (1u << i));
    LzxCode t;
    CHECK(!lzx_code(&t, (u8[]){1, 1, 1}, 3, 0));
    CHECK(!lzx_code(&t, (u8[]){0, 0}, 2, 0));
    CHECK(!lzx_code(&t, (u8[]){17, 1}, 2, 0));
    CHECK(!lzx_code(&t, (u8[]){2, 2}, 2, 0));
    plain();
    literals();
    matches();
    quit(0);
}
