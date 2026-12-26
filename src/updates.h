#include "encoding.h"
// Lossless RGB24. All inputs are complete, validated P6 frames from one
// display. A new viewer starts at serial 1 with no reference pixels.
enum {
    UpdateHeader = 12,
    PpmHeader = sizeof header - 1,
    RgbLength = FrameSize - PpmHeader,
    PixelCount = RgbLength / 3,
    RunLimit = 16384,
    RawRgb = 0,
    FullRgb = 1,
    DeltaRgb = 2
};
_Static_assert(RgbLength == 320 * 96 * 3 && UpdateHeader <= PpmHeader, "RGB wire size");
static int same_rgb(const u8 *a, const u8 *b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}
static unsigned record_kind(const u8 *pixels, const u8 *old, unsigned i) {
    if (old && same_rgb(pixels + 3 * i, old + 3 * i))
        return 2;
    return i + 1 < PixelCount && same_rgb(pixels + 3 * i, pixels + 3 * i + 3);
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
        while (i < limit) {
            if (kind == 2) {
                if (!same_rgb(pixels + 3 * i, old + 3 * i))
                    break;
            } else if (kind == 1) {
                if (!same_rgb(pixels + 3 * i, pixels + 3 * start))
                    break;
            } else if (record_kind(pixels, old, i))
                break;
            i++;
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
    dst[2] = 1;
    dst[3] = !bytes ? RawRgb : previous ? DeltaRgb : FullRgb;
    if (!bytes) {
        memcpy(dst + UpdateHeader, pixels, RgbLength);
        bytes = RgbLength;
    }
    encode(dst + 4, 4, bytes);
    encode(dst + 8, 4, serial);
    return bytes + UpdateHeader;
}
