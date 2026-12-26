// Build-only converter for the single reviewed, unhinted font in
// tools/font-pack. Assumes straight contours and simple composite aliases.
// No TrueType interpreter. No font program is copied or executed.
#include "../src/linux.h"
#include "../src/bytes.h"
enum { InputBytes = 2069236, Count = 8231, Record = 38, MaximumPoints = 256 };
static u8 source[InputBytes + 1], bitmap[8 + Count * Record];
static unsigned glyf, loca, hmtx, metrics, glyph_count, long_offsets;
static u8 byte(unsigned p) {
    if (p >= InputBytes)
        quit(2);
    return source[p];
}
static unsigned be16(unsigned p) {
    return 256u * byte(p) + byte(p + 1);
}
static unsigned be32(unsigned p) {
    return 65536u * be16(p) + be16(p + 2);
}
static void le(u8 *p, unsigned n, u32 x) {
    for (unsigned i = 0; i < n; i++)
        p[i] = x >> (8 * i);
}
static unsigned table(const char *tag) {
    for (unsigned i = 0; i < be16(4); i++) {
        unsigned p = 12 + 16 * i;
        if (byte(p) == tag[0] && byte(p + 1) == tag[1] && byte(p + 2) == tag[2] &&
            byte(p + 3) == tag[3]) {
            unsigned start = be32(p + 8);
            if (start > InputBytes || be32(p + 12) > InputBytes - start)
                quit(3);
            return start;
        }
    }
    quit(4);
}
static unsigned offset(unsigned g) {
    if (g > glyph_count)
        quit(5);
    return glyf + (long_offsets ? be32(loca + 4 * g) : 2 * be16(loca + 2 * g));
}
static unsigned decode_axis(unsigned p, int *x, const u8 *flags, unsigned n, unsigned axis) {
    int coord = 0;
    for (unsigned i = 0; i < n; i++) {
        int positive = flags[i] & (16 << axis);
        if (flags[i] & (2 << axis))
            coord += positive ? (int)byte(p++) : -(int)byte(p++);
        else if (!positive) {
            coord += (short)be16(p);
            p += 2;
        }
        if (coord < -4000 || coord > 4000)
            quit(6);
        x[i] = coord;
    }
    return p;
}
static void render(unsigned g, u8 *out) {
    unsigned advance = be16(hmtx + 4 * (g < metrics ? g : metrics - 1));
    unsigned width = advance <= 600 ? 8 : 16;
    le(out + 4, 2, width);
    unsigned start = offset(g);
    if (offset(g + 1) == start)
        return;
    if (be16(start) == 65535) {
        if (be16(start + 10) != 518 || be16(start + 14) != 0)
            quit(7);
        g = be16(start + 12);
        start = offset(g);
    }
    unsigned contours = be16(start);
    if (!contours || contours > MaximumPoints)
        quit(8);
    unsigned ends = start + 10, p = ends + contours * 2;
    unsigned count = be16(p - 2) + 1;
    if (count > MaximumPoints || be16(p) != 0)
        quit(9);
    p += 2;
    u8 flags[MaximumPoints];
    unsigned used = 0;
    while (used < count) {
        u8 flag = byte(p++);
        unsigned reps = flag & 8 ? 1u + byte(p++) : 1u;
        if (!(flag & 1) || reps > count - used)
            quit(10);
        while (reps--)
            flags[used++] = flag;
    }
    int x[MaximumPoints], y[MaximumPoints];
    p = decode_axis(p, x, flags, count, 0);
    p = decode_axis(p, y, flags, count, 1);
    if (p > offset(g + 1))
        quit(11);
    for (unsigned row = 0; row < 16; row++) {
        int py = 815 - 62 * (int)row;
        int winding[16] = {0};
        unsigned first = 0;
        for (unsigned k = 0; k < contours; k++) {
            unsigned last = be16(ends + 2 * k);
            if (last < first || last >= count)
                quit(12);
            unsigned j = last;
            for (unsigned i = first; i <= last; j = i++) {
                if ((y[j] > py) == (y[i] > py))
                    continue;
                int dy = y[i] - y[j], dx = x[i] - x[j];
                for (unsigned col = 0; col < width; col++) {
                    int px = width == 8 ? 33 + 62 * (int)col : 65 + 62 * (int)col;
                    int side = (x[j] - px) * dy + (py - y[j]) * dx;
                    if (dy > 0 && side > 0)
                        winding[col]++;
                    if (dy < 0 && side < 0)
                        winding[col]--;
                }
            }
            first = last + 1;
        }
        unsigned bits = 0;
        for (unsigned col = 0; col < width; col++)
            if (winding[col])
                bits |= 1u << col;
        le(out + 6 + 2 * row, 2, bits);
    }
}
void boot(void) {
    unsigned n = 0;
    while (n < sizeof source) {
        long bytes = call(Read, 0, source + n, sizeof source - n);
        if (bytes < 0)
            quit(13);
        if (!bytes)
            break;
        n += bytes;
    }
    if (n != InputBytes || be32(0) != 65536)
        quit(14);
    unsigned head = table("head"), cmap = table("cmap"), map = 0;
    glyph_count = be16(table("maxp") + 4);
    long_offsets = be16(head + 50);
    metrics = be16(table("hhea") + 34);
    if (be16(head + 18) != 1000 || long_offsets > 1 || !metrics || glyph_count != 9362)
        quit(15);
    glyf = table("glyf");
    loca = table("loca");
    hmtx = table("hmtx");
    for (unsigned i = 0; i < be16(cmap + 2); i++) {
        unsigned p = cmap + 4 + 8 * i;
        if (be16(p) == 3 && be16(p + 2) == 10)
            map = cmap + be32(p + 4);
    }
    if (!map || be16(map) != 12)
        quit(16);
    memcpy(bitmap, "IBF1", 4);
    le(bitmap + 4, 4, Count);
    unsigned used = 0, last = 0;
    for (unsigned i = 0; i < be32(map + 12); i++) {
        unsigned p = map + 16 + i * 12, first = be32(p), end = be32(p + 4);
        if (end > 0x10ffff || end < first)
            quit(17);
        for (unsigned ch = first; ch <= end; ch++) {
            if (used >= Count || (used && ch <= last))
                quit(18);
            last = ch;
            u8 *entry = bitmap + 8 + Record * used++;
            le(entry, 4, ch);
            render(be32(p + 8) + ch - first, entry);
        }
    }
    if (used != Count)
        quit(19);
    unsigned sent = 0;
    while (sent < sizeof bitmap) {
        long k = call(Write, 1, bitmap + sent, sizeof bitmap - sent);
        if (k <= 0)
            quit(20);
        sent += k;
    }
    quit(0);
}
