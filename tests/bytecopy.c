// The runtime supplies its own freestanding byte functions. Check the
// exact memory extent, not just the return value or the central block.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/encoding.h"
#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c))                                                                                  \
            quit(__LINE__ % 251 + 1);                                                              \
    } while (0)
enum { Region = 65536, Window = 224 };
static u8 *region(void) {
    // 64 KiB is a multiple of each supported host page size. Unmap the
    // outside regions to catch even a read that straddles the last byte.
    long p = sys(Map, 0, 3 * Region, 3, 0x22, -1);
    CHECK(p > 0);
    CHECK(!call(UnmapHost, p, Region, 0));
    CHECK(!call(UnmapHost, p + 2 * Region, Region, 0));
    return (u8 *)(p + Region);
}
static u8 pattern(unsigned i) {
    return (u8)(i * 103u + (i >> 4) + 1);
}
static void reset(u8 *p, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        p[i] = pattern(i);
}
static void verify_move(u8 *p, unsigned d, unsigned s, unsigned n) {
    reset(p, Window);
    CHECK(memmove(p + d, p + s, n) == p + d);
    for (unsigned i = 0; i < Window; ++i)
        CHECK(p[i] == pattern(i >= d && i < d + n ? s + (i - d) : i));
}
static void verify_edges(u8 *p, u8 *q, unsigned n) {
    for (unsigned side = 0; side < 4; ++side) {
        u8 *d = p + ((side & 1) ? Region - n : 0);
        u8 *s = q + ((side & 2) ? Region - n : 0);
        // Include a zero-length operation at the first inaccessible byte.
        reset(s, n);
        CHECK(memset(d, -259, n) == d);
        for (unsigned i = 0; i < n; i++)
            CHECK(d[i] == 253);
        CHECK(memcpy(d, s, n) == d);
        for (unsigned i = 0; i < n; i++)
            CHECK(d[i] == pattern(i) && s[i] == pattern(i));
        CHECK(memset(d, 0, n) == d && memmove(d, s, n) == d);
        for (unsigned i = 0; i < n; i++)
            CHECK(d[i] == pattern(i));
    }
}
// Exercise both the constant-width and computed-width paths. Force a
// separate read of the result, so a store followed by its own load
// cannot fold into a tautology.
static __attribute__((noinline)) u64 read_field(const u8 *p, unsigned n, int fixed) {
    if (fixed) {
        if (n == 2)
            return decode(p, 2);
        if (n == 4)
            return decode(p, 4);
        if (n == 8)
            return decode(p, 8);
    }
    return decode(p, n);
}
static __attribute__((noinline)) void write_field(u8 *p, unsigned n, u64 x, int fixed) {
    if (fixed && n == 2)
        encode(p, 2, x);
    else if (fixed && n == 4)
        encode(p, 4, x);
    else if (fixed && n == 8)
        encode(p, 8, x);
    else
        encode(p, n, x);
}
static void fields(u8 *p) {
    static const u8 bytes[8] = {0xed, 0x73, 0x80, 0, 0x5a, 0xff, 0x10, 0xb4};
    for (unsigned n = 0; n <= 8; n++)
        for (unsigned i = 0; i < 34; i++) {
            unsigned at = i < 33 ? i : Region - n;
            for (unsigned fixed = 0; fixed < 2; ++fixed) {
                if (at)
                    p[at - 1] = 0xaa;
                if (at + n < Region)
                    p[at + n] = 0xbb;
                for (unsigned j = 0; j < n; j++)
                    p[at + j] = 0xce;
                write_field(p + at, n, 0xb410ff5a008073edul, fixed);
                CHECK(!at || p[at - 1] == 0xaa);
                CHECK(at + n == Region || p[at + n] == 0xbb);
                u64 expected = 0;
                for (unsigned j = n; j; j--) {
                    CHECK(p[at + j - 1] == bytes[j - 1]);
                    expected = expected * 256 + bytes[j - 1];
                }
                CHECK(read_field(p + at, n, fixed) == expected);
            }
        }
}
void boot(void) {
    u8 *p = region(), *q = region();
    fields(p);
    reset(q, Window);
    for (unsigned n = 0; n <= 128; ++n) {
        for (unsigned at = 0; at < 32; ++at) {
            unsigned s = (at * 7 + n) & 31;
            int value = 0x101 + n + at;
            reset(p, Window);
            CHECK(memset(p + at, value, n) == p + at);
            for (unsigned i = 0; i < Window; i++)
                CHECK(p[i] == (i < at || i >= at + n ? pattern(i) : (u8)value));
            CHECK(memcpy(p + at, q + s, n) == p + at);
            for (unsigned i = 0; i < Window; i++)
                CHECK(p[i] == pattern(i < at || i >= at + n ? i : i - at + s));
            for (unsigned distance = 0; distance <= 33; ++distance) {
                verify_move(p, at, at + distance, n);
                verify_move(p, at + distance, at, n);
            }
        }
        verify_edges(p, q, n);
    }
    for (unsigned k = 1; k <= 16; ++k) {
        verify_edges(p, q, (1u << k) - 1);
        verify_edges(p, q, 1u << k);
    }
    CHECK(!call(UnmapHost, p, Region, 0));
    CHECK(!call(UnmapHost, q, Region, 0));
    quit(0);
}
