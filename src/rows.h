#pragma once
#include "geometry.h"
#include "encoding.h"
// Private wide display pipe. A packet commits one pane or a fully
// composited screen atomically. Each changed row
// contains just its first through last differing 16-byte blocks. The first
// reference frame is zero. No client can choose dimensions or stride.
enum {
    RowMagic = 0x31524249, // IBR1
    RowHeader = 16,
    RowWidth = 3 * MaxWidth,
    RowBlocks = RowWidth / 16,
    RowLimit = RowHeader + MaxHeight * (4 + RowWidth),
    ScreenRows = 2,
    ScreenLimit = RowHeader + MaxHeight * (4 + RowWidth * 2),
    TallRows = 3,
    TallLimit = RowHeader + TallHeight * (4 + RowWidth * 2)
};
#define ActiveScreenLimit (tall_screen ? TallLimit : ScreenLimit)
#define ActiveScreenRows (tall_screen ? TallRows : ScreenRows)
_Static_assert(RowBlocks * 2 <= 255 && RowWidth % 16 == 0 && TallHeight <= 65535, "row bounds");
_Static_assert(RowLimit <= (unsigned)LargeFrame, "packet fits input arena");
static inline int same_block(const u8 *a, const u8 *b) {
    u64 x[2], y[2];
    __builtin_memcpy(x, a, 16);
    __builtin_memcpy(y, b, 16);
    return ((x[0] ^ y[0]) | (x[1] ^ y[1])) == 0;
}
typedef struct {
    u16 y;
    u8 lo, hi;
} RowSpan;
static inline unsigned update_row(RowSpan *span, unsigned y, unsigned blocks, u8 *shown,
                                  const u8 *drawn) {
    unsigned lo = 0, hi = blocks;
    while (lo < hi && same_block(drawn + lo * 16, shown + lo * 16))
        lo++;
    if (lo == hi)
        return 0;
    while (hi > lo + 1 && same_block(drawn + (hi - 1) * 16, shown + (hi - 1) * 16))
        hi--;
    *span = (RowSpan){y, lo, hi};
    unsigned length = (hi - lo) * 16;
    memcpy(shown + lo * 16, drawn + lo * 16, length);
    return length + 4;
}
static inline unsigned serialize_row(u8 *to, RowSpan span, const u8 *shown) {
    encode(to, 2, span.y);
    to[2] = span.lo;
    to[3] = span.hi;
    unsigned length = (span.hi - span.lo) * 16;
    memcpy(to + 4, shown + span.lo * 16, length);
    return length + 4;
}
static inline unsigned append_row(u8 *to, unsigned y, unsigned blocks, u8 *shown, const u8 *drawn) {
    RowSpan span;
    if (!update_row(&span, y, blocks, shown, drawn))
        return 0;
    return serialize_row(to, span, shown);
}
static inline unsigned finish_rows(u8 *wire, unsigned n, u32 serial, unsigned pane) {
    encode(wire, 4, RowMagic);
    encode(wire + 4, 4, n);
    encode(wire + 8, 4, serial);
    encode(wire + 12, 4, pane);
    return n;
}
static inline unsigned pack_rows(u8 *wire, unsigned pane, u32 serial, u8 *shown, const u8 *drawn) {
    unsigned n = RowHeader;
    for (unsigned y = 0; y < MaxHeight; y++) {
        unsigned offset = (y * 2 + pane) * RowWidth;
        n += append_row(wire + n, y, RowBlocks, shown + offset, drawn + offset);
    }
    return finish_rows(wire, n, serial, pane);
}
// Inspect only the fixed prefix before accepting a payload of bounded size.
static inline unsigned row_length(const u8 *wire, u32 serial, int screen) {
    unsigned n = decode(wire + 4, 4), pane = decode(wire + 12, 4);
    if (decode(wire, 4) != RowMagic || n < RowHeader ||
        n > (screen ? ActiveScreenLimit : RowLimit) || decode(wire + 8, 4) != serial ||
        (screen ? pane != ActiveScreenRows : pane > 1))
        return 0;
    return n;
}
static inline int apply_rows(u8 *rgb, const u8 *wire, unsigned bytes, u32 serial, int screen) {
    if (bytes < RowHeader || row_length(wire, serial, screen) != bytes)
        return 0;
    unsigned pane = screen ? 0 : decode(wire + 12, 4);
    unsigned blocks = screen ? RowBlocks * 2 : RowBlocks;
    // Reject a malformed tail without changing the last valid frame.
    for (unsigned pass = 0; pass < 2; pass++) {
        unsigned next = 0;
        for (unsigned i = RowHeader; i < bytes;) {
            if (bytes - i < 4)
                return 0;
            unsigned y = decode(wire + i, 2), lo = wire[i + 2], hi = wire[i + 3];
            if (y < next || y >= (screen && tall_screen ? TallHeight : MaxHeight) || hi > blocks ||
                lo >= hi)
                return 0;
            unsigned length = (hi - lo) * 16;
            if (bytes - i - 4 < length)
                return 0;
            if (pass)
                memcpy(rgb + (2 * y + pane) * RowWidth + 16 * lo, wire + i + 4, length);
            next = y + 1;
            i += 4 + length;
        }
    }
    return 1;
}
