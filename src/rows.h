#pragma once
#include "geometry.h"
#include "encoding.h"
// Private wide display pipe. A packet commits one pane; each changed row
// contains just its first through last differing 16-byte blocks. The first
// reference frame is zero. No client can choose dimensions or stride.
enum {
    RowMagic = 0x31524249, // IBR1
    RowHeader = 16,
    RowWidth = 3 * MaxWidth,
    RowBlocks = RowWidth / 16,
    RowLimit = RowHeader + MaxHeight * (4 + RowWidth)
};
_Static_assert(RowBlocks <= 255 && RowWidth % 16 == 0 && MaxHeight <= 65535, "row bounds");
_Static_assert(RowLimit <= (unsigned)LargeFrame, "packet fits input arena");
static inline int same_block(const u8 *a, const u8 *b) {
    u64 x[2], y[2];
    __builtin_memcpy(x, a, 16);
    __builtin_memcpy(y, b, 16);
    return ((x[0] ^ y[0]) | (x[1] ^ y[1])) == 0;
}
static inline unsigned pack_rows(u8 *wire, unsigned pane, u32 serial, u8 *shown, const u8 *drawn) {
    unsigned n = RowHeader;
    for (unsigned y = 0; y < MaxHeight; y++) {
        unsigned offset = (y * 2 + pane) * RowWidth;
        const u8 *a = drawn + offset;
        u8 *b = shown + offset;
        unsigned lo = 0, hi = RowBlocks;
        while (lo < hi && same_block(a + lo * 16, b + lo * 16))
            lo++;
        if (lo == hi)
            continue;
        while (hi > lo + 1 && same_block(a + (hi - 1) * 16, b + (hi - 1) * 16))
            hi--;
        encode(wire + n, 2, y);
        wire[n + 2] = lo;
        wire[n + 3] = hi;
        unsigned length = (hi - lo) * 16;
        memcpy(wire + n + 4, a + lo * 16, length);
        memcpy(b + lo * 16, a + lo * 16, length);
        n += 4 + length;
    }
    encode(wire, 4, RowMagic);
    encode(wire + 4, 4, n);
    encode(wire + 8, 4, serial);
    encode(wire + 12, 4, pane);
    return n;
}
// Inspect only the fixed prefix before accepting a payload of bounded size.
static inline unsigned row_length(const u8 *wire, u32 serial) {
    unsigned n = decode(wire + 4, 4);
    if (decode(wire, 4) != RowMagic || n < RowHeader || n > RowLimit ||
        decode(wire + 8, 4) != serial || decode(wire + 12, 4) > 1)
        return 0;
    return n;
}
static inline int apply_rows(u8 *rgb, const u8 *wire, unsigned bytes, u32 serial) {
    if (bytes < RowHeader || row_length(wire, serial) != bytes)
        return 0;
    unsigned pane = decode(wire + 12, 4);
    // Reject a malformed tail without changing the last valid frame.
    for (unsigned pass = 0; pass < 2; pass++) {
        unsigned next = 0;
        for (unsigned i = RowHeader; i < bytes;) {
            if (bytes - i < 4)
                return 0;
            unsigned y = decode(wire + i, 2), lo = wire[i + 2], hi = wire[i + 3];
            if (y < next || y >= MaxHeight || hi > RowBlocks || lo >= hi)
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
