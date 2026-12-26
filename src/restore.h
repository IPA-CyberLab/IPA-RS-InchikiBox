#pragma once
#include "updates.h"
// A transport never negotiates a new geometry or chooses an allocation size.
// After reconnect the caller resets the expected serial to one.
static unsigned update_length(const u8 *p, u32 serial) {
    if (!serial || p[0] != 'I' || p[1] != 'B' || p[2] != (wide_screen ? 2 : 1) || p[3] > DeltaRgb ||
        (p[3] == DeltaRgb && serial == 1) || decode(p + 8, 4) != serial)
        return 0;
    u32 bytes = decode(p + 4, 4);
    if (p[3] == RawRgb ? bytes != RgbLength : bytes < 2 || bytes >= RgbLength)
        return 0;
    return UpdateHeader + bytes;
}
static int restore_records(u8 *out, const u8 *p, unsigned length) {
    unsigned i = UpdateHeader, pixels = 0;
    while (i < length) {
        if (length - i < 2)
            return 0;
        unsigned tag = decode(p + i, 2), count = (tag & 0x3fff) + 1, kind = tag >> 14;
        i += 2;
        if (count > PixelCount - pixels || kind == 3 || (kind == 2 && p[3] != DeltaRgb))
            return 0;
        unsigned n = kind == 0 ? count * 3 : kind == 1 ? 3 : 0;
        if (n > length - i)
            return 0;
        if (out && n) {
            u8 *at = out + pixels * 3;
            if (!kind)
                memcpy(at, p + i, n);
            else
                for (unsigned j = 0; j < count; j++)
                    memcpy(at + 3 * j, p + i, 3);
        }
        pixels += count;
        i += n;
    }
    return pixels == PixelCount;
}
// A malformed last record must never leave a partial image in the reference.
// The caller owns both disjoint buffers for the duration of both passes.
static int restore_frame(u8 *frame, const u8 *p, unsigned length, u32 serial) {
    if (length < UpdateHeader || update_length(p, serial) != length)
        return 0;
    if (p[3] == RawRgb)
        memcpy(frame + PpmHeader, p + UpdateHeader, RgbLength);
    else {
        if (!restore_records(0, p, length))
            return 0;
        restore_records(frame + PpmHeader, p, length);
    }
    memcpy(frame, ppm_header(), PpmHeader);
    return 1;
}
