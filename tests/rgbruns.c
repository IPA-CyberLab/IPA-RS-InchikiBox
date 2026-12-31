// Differential test of the display encoder. Only the deployed encoder
// is used in the runtime. Its scalar predecessor is kept here for timing.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/geometry.h"
#include "../src/updates.h"

#define CHECK(v)                                                                                   \
    do {                                                                                           \
        if (!(v))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static u8 source[TallFrame], old[TallFrame], baseline[TallFrame], result[TallFrame];

static int equal_one(const u8 *a, const u8 *b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}
// Specification by single-pixel comparisons. An unchanged run has priority
// at the beginning of a record. A solid run can span unchanged pixels.
static unsigned kind(const u8 *frame, const u8 *last, unsigned i) {
    if (last && equal_one(frame + 3 * i, last + 3 * i))
        return 2;
    if (i + 1 < PixelCount && equal_one(frame + 3 * i, frame + 3 * (i + 1)))
        return 1;
    return 0;
}
static unsigned scalar(u8 *out, const u8 *frame, const u8 *last) {
    unsigned at = 0;
    for (unsigned i = 0; i < PixelCount;) {
        unsigned start = i, k = kind(frame, last, i);
        const u8 *first = frame + 3 * i++;
        unsigned limit = start + RunLimit;
        if (limit > PixelCount)
            limit = PixelCount;
        while (i < limit) {
            const u8 *p = frame + 3 * i;
            if (k == 2   ? !equal_one(p, last + 3 * i)
                : k == 1 ? !equal_one(p, first)
                         : kind(frame, last, i))
                break;
            i++;
        }
        unsigned length = i - start;
        unsigned bytes = k == 2 ? 0 : k == 1 ? 3 : 3 * length;
        if (at + 2 + bytes >= RgbLength)
            return 0;
        encode(out + at, 2, k * 16384 + length - 1);
        memcpy(out + at + 2, first, bytes);
        at += 2 + bytes;
    }
    return at;
}
static unsigned compare(const u8 *frame, const u8 *last) {
    unsigned n = scalar(baseline, frame, last);
    memset(result + RgbLength, 0xa5, 8);
    CHECK(encode_records(result, frame, last) == n);
    for (unsigned j = 0; j < n; j++)
        CHECK(baseline[j] == result[j]);
    for (unsigned j = 0; j < 8; j++)
        CHECK(result[RgbLength + j] == 0xa5);
    return n;
}
static void boundaries(void) {
    // Each channel, alignment and mismatch location, including the last
    // pixel in the tail. Compare with a second frame and the preceding pixel.
    for (unsigned shift = 0; shift < 16; shift++) {
        u8 *p = source + shift;
        u8 *q = old + 15 - shift;
        memset(p, 0x63, 3 * 66);
        memset(q, 0x63, 3 * 66);
        for (unsigned len = 0; len <= 64; len++) {
            CHECK(matching_pixels(p, q, len) == len);
            for (unsigned k = 0; k < 3 * len; k++) {
                p[3 + k]++;
                CHECK(matching_pixels(p + 3, q, len) == k / 3);
                CHECK(matching_pixels(p + 3, p, len) == k / 3);
                p[3 + k]--;
            }
        }
    }
    for (unsigned i = 0; i < RgbLength; ++i)
        old[i] = i % 3 * 77;
    memcpy(source, old, RgbLength);
    for (unsigned i = 0; i < 17; i++) {
        unsigned pixel = RunLimit - 8 + i;
        source[3 * pixel + i % 3] ^= 0x80;
        source[RgbLength - i - 1] ^= 0x11;
        compare(source, old);
        compare(source, 0);
    }
}
// A mixed literal prefix followed by compressible pixels cannot fall
// back to a raw frame. Exercise every offset in the five-pixel skip and
// both sides of the maximum record length.
static void transitions(void) {
    for (unsigned i = 0; i < RgbLength; i++) {
        source[i] = i < 3 * (RunLimit + 96) ? (u8)(i * 53 + 11) : 0x73;
        old[i] = (u8)(source[i] ^ 0x31);
    }
    for (unsigned k = 0; k < 96; ++k) {
        unsigned at = 3 * (RunLimit - 48 + k);
        switch (k % 4) {
        case 0:
            memcpy(source + at + 3, source + at, 3);
            break;
        case 1:
            memcpy(old + at, source + at, 3);
            break;
        case 2:
            source[at + 4] = source[at + 1];
            break;
        case 3:
            source[at + 1] = old[at + 1];
            break;
        }
    }
    for (unsigned k = 0; k < 16; k++) {
        CHECK(compare(source + k, old + k));
        CHECK(compare(source + k, 0));
    }
}
static void guard_test(void) {
    // Use a multiple of 64 KiB so the last RGB triple abuts an unmapped
    // region on all supported Linux host page sizes.
    enum { Guard = 65536, Extent = (TallFrame + Guard - 1) / Guard * Guard };
    long mapping = sys(Map, 0, Extent + Guard, 3, 0x22, -1);
    CHECK(mapping > 0);
    u8 *end = (u8 *)mapping + Extent;
    CHECK(!call(UnmapHost, end, Guard, 0));
    u8 *p = end - RgbLength;
    for (unsigned i = 0; i < RgbLength; i++)
        p[i] = old[i] = (u8)(i % 3 * 89);
    compare(p, old);
    compare(old, p);
    compare(p, 0);
    for (unsigned i = 0; i < 160; i++) {
        p[RgbLength - 1 - i] = (u8)(i * 53);
        unsigned len = i / 3;
        CHECK(matching_pixels(end - 3 * len, end - 3 * len, len) == len);
        unsigned offset = PixelCount - len;
        unsigned expected = offset;
        while (expected < PixelCount && !kind(p, 0, expected))
            ++expected;
        CHECK(literal_end(p, 0, offset, PixelCount) == expected);
        expected = offset;
        while (expected < PixelCount && !kind(old, p, expected))
            ++expected;
        CHECK(literal_end(old, p, offset, PixelCount) == expected);
    }
    compare(p, old);
    compare(old, p);
    compare(p, 0);
    CHECK(!call(UnmapHost, mapping, Extent, 0));
}
static u64 now(void) {
    long t[2];
    CHECK(call(Clock, 1, t, 0) == 0);
    return t[0] * 1000000000ul + t[1];
}
static void put(const char *s) {
    unsigned n = 0;
    while (s[n])
        n++;
    CHECK(call(Write, 1, s, n) == (long)n);
}
static void value(u64 v) {
    char buf[24];
    char *p = buf + sizeof(buf);
    *--p = 0;
    do {
        *--p = '0' + v % 10;
    } while ((v /= 10));
    *--p = '\t';
    put(p);
}
typedef unsigned Encoder(u8 *, const u8 *, const u8 *);
enum { Tries = 7, Batch = 8 };
__attribute__((noinline)) static u64 measure(Encoder *fn, const u8 *last, unsigned expected) {
    u64 start = now();
    for (unsigned i = 0; i < Batch; i++) {
        __asm__ volatile("" ::: "memory");
        CHECK(fn(result, source, last) == expected);
    }
    return now() - start;
}
static u64 median(u64 *elapsed) {
    for (unsigned i = 1; i < Tries; ++i) {
        for (unsigned j = i; j && elapsed[j - 1] > elapsed[j]; --j) {
            u64 swap = elapsed[j - 1];
            elapsed[j - 1] = elapsed[j];
            elapsed[j] = swap;
        }
    }
    return elapsed[Tries / 2];
}
static void test(const char *name, const u8 *last, int benchmark) {
    unsigned n = compare(source, last);
    if (!benchmark)
        return;
    u64 slow[Tries], fast[Tries];
    for (unsigned k = 0; k < Tries; k++) {
        if (!(k & 1))
            slow[k] = measure(scalar, last, n);
        fast[k] = measure(encode_records, last, n);
        if (k & 1)
            slow[k] = measure(scalar, last, n);
    }
    put("display-encoder\t");
    put(name);
    value(2 * Width);
    value(Height);
    value(n ? n : RgbLength);
    value(Batch);
    value(median(slow));
    value(median(fast));
    put("\n");
}
static void cases(int bench) {
    guard_test();
    for (unsigned i = 0; i < RgbLength; i++)
        source[i] = i % 3 * 87;
    test("solid", 0, bench);
    for (unsigned i = 0; i < RgbLength; i++)
        old[i] = source[i] = (u8)(37 * i + (i >> 8));
    test("unchanged", old, bench);
    unsigned stride = 2 * Width;
    for (unsigned y = 0; y < 16; y++)
        for (unsigned x = 0; x < 16; x++)
            source[3 * ((Height / 2 + y) * stride + x + 7) + (x + y) % 3] ^= x + y + 1;
    test("patch", old, bench);
    test("raw", 0, bench);
    for (unsigned i = 0; i < RgbLength; i++)
        old[i] ^= 0x4a;
    test("changed", old, bench);
    for (unsigned i = 0; i < PixelCount; i++) {
        unsigned tile = (i / stride) / 8 + (i % stride) / 8;
        for (unsigned j = 0; j < 3; j++)
            source[3 * i + j] = (u8)(tile * 13 + j);
    }
    test("tiles", 0, bench);
    u32 v = 241;
    for (unsigned i = 0; i < RgbLength; ++i) {
        v = v * 1664525u + 1013904223u;
        source[i] = v >> 24;
    }
    test("mixed", old, bench);
    for (unsigned i = 0; i < PixelCount; ++i)
        source[3 * i + 1] = 0x5a;
    test("shared", 0, bench);
    for (unsigned i = 0; i < PixelCount; i++) {
        unsigned k = (i / 2) * 3;
        if ((i & 1) && !(i % 5)) {
            for (unsigned c = 0; c < 3; c++)
                source[k + c + 3] = source[k + c];
        }
    }
    test("pairs", 0, bench);
}
void boot(long *arg) {
    int bench = arg[0] == 2;
    CHECK(arg[0] == 1 || bench);
    if (bench) {
        const char *name = (const char *)arg[2];
        for (unsigned i = 0; i < sizeof "--measure"; i++)
            CHECK(name[i] == "--measure"[i]);
    }
    boundaries();
    transitions();
    cases(0);
    wide_screen = 1;
    cases(bench);
    tall_screen = 1;
    cases(bench);
    quit(0);
}
