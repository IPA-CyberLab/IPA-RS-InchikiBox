#pragma once
#include "encoding.h"
// Lossless RGB24. All inputs are complete, validated P6 frames from one
// display. A new viewer starts at serial 1 with no reference pixels.
enum { UpdateHeader = 12, RunLimit = 16384, RawRgb = 0, FullRgb = 1, DeltaRgb = 2 };
_Static_assert(UpdateHeader < sizeof CompactHeader && UpdateHeader < sizeof WideHeader,
               "RGB wire size");
static int same_rgb(const u8 *a, const u8 *b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}
static unsigned record_kind(const u8 *pixels, const u8 *old, unsigned i) {
    if (old && same_rgb(pixels + 3 * i, old + 3 * i))
        return 2;
    return i + 1 < PixelCount && same_rgb(pixels + 3 * i, pixels + 3 * i + 3);
}
static u64 rgb_word_difference(const u8 *a, const u8 *b) {
    u64 left, right;
    __builtin_memcpy(&left, a, 8);
    __builtin_memcpy(&right, b, 8);
    return left ^ right;
}
// Compare 16 whole RGB triples at a time. A flat run is equivalent to
// comparing with the same sequence shifted back by one pixel. Both inputs
// may be unaligned and overlap. Keep the exact first mismatch and never
// read beyond the supplied pixel count.
static unsigned matching_pixels(const u8 *a, const u8 *b, unsigned count) {
    unsigned n = 0;
    while (count - n >= 16) {
        u64 diff = 0;
        const u8 *x = a + 3 * n, *y = b + 3 * n;
        for (unsigned j = 0; j < 48; j += 8)
            diff |= rgb_word_difference(x + j, y + j);
        if (diff) {
            // A pixel can straddle words. Convert the bit offset only after
            // finding the first different word on our little-endian hosts.
            for (unsigned j = 0; j < 48; j += 8) {
                u64 bits = rgb_word_difference(x + j, y + j);
                if (bits)
                    return n + (8 * j + __builtin_ctzll(bits)) / 24;
            }
        }
        n += 16;
    }
    while (n < count && same_rgb(a + 3 * n, b + 3 * n))
        n++;
    return n;
}
// A literal record can skip five pixels if none of the component bytes
// match either the next pixel or a previous frame. This is conservative:
// a matching channel alone is never evidence for a repeat or copy tag.
typedef u8 RgbChannels __attribute__((vector_size(16)));
static unsigned literal_end(const u8 *pixels, const u8 *old, unsigned i, unsigned limit) {
    while (limit - i >= 7) {
        RgbChannels here, next, previous;
        __builtin_memcpy(&here, pixels + 3 * i, 16);
        __builtin_memcpy(&next, pixels + 3 * i + 3, 16);
        RgbChannels possible = (RgbChannels)(here == next);
        if (old) {
            __builtin_memcpy(&previous, old + 3 * i, 16);
            possible |= (RgbChannels)(here == previous);
        }
        if (__builtin_reduce_or(possible)) {
            const unsigned end = i + 5;
            for (; i < end; ++i)
                if (record_kind(pixels, old, i))
                    return i;
        } else
            i += 5;
    }
    while (i < limit && !record_kind(pixels, old, i))
        i++;
    return i;
}
// Emit 16-bit little-endian tags: kind in bits 15:14, count minus 1 in
// bits 13:0. Zero means the raw image is at least as compact.
static unsigned encode_records(u8 *dst, const u8 *pixels, const u8 *old) {
    unsigned wrote = 0;
    for (unsigned i = 0; i < PixelCount;) {
        unsigned start = i;
        unsigned kind = record_kind(pixels, old, i++);
        unsigned limit = start + RunLimit;
        if (limit > PixelCount)
            limit = PixelCount;
        if (kind) {
            // A solid run was selected only after comparing the first pair.
            // Resolve short runs without loading a whole group of 16 pixels.
            if (kind == 1)
                ++i;
            const u8 *next = pixels + 3 * i;
            const u8 *reference = kind == 2 ? old + 3 * i : next - 3;
            if (i < limit && same_rgb(next, reference))
                i += 1 + matching_pixels(next + 3, reference + 3, limit - i - 1);
        } else {
            i = literal_end(pixels, old, i, limit);
        }
        unsigned count = i - start;
        unsigned length = kind == 2 ? 0 : kind == 1 ? 3 : 3 * count;
        if (wrote + length + 2 >= RgbLength)
            return 0;
        encode(dst + wrote, 2, (kind << 14) | (count - 1));
        memcpy(dst + wrote + 2, pixels + 3 * start, length);
        wrote += length + 2;
    }
    return wrote;
}
static unsigned encode_frame(u8 *dst, const u8 *frame, const u8 *previous, u32 serial) {
    const u8 *pixels = frame + PpmHeader;
    unsigned bytes =
        encode_records(dst + UpdateHeader, pixels, previous ? previous + PpmHeader : 0);
    dst[0] = 'I';
    dst[1] = 'B';
    dst[2] = FrameVersion;
    dst[3] = !bytes ? RawRgb : previous ? DeltaRgb : FullRgb;
    if (!bytes) {
        memcpy(dst + UpdateHeader, pixels, RgbLength);
        bytes = RgbLength;
    }
    encode(dst + 4, 4, bytes);
    encode(dst + 8, 4, serial);
    return bytes + UpdateHeader;
}
