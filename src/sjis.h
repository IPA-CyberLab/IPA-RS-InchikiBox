// The Japanese target's ANSI codec is also used by on-disk shell links.
#pragma once
#include "jis.h"
static u32 decode_sjis(const u8 *s, u32 left, unsigned *used) {
    unsigned b = s[0];
    *used = 1;
    if (b <= 0x80)
        return b;
    if (b >= 0xa1 && b <= 0xdf)
        return 0xff61 + b - 0xa1;
    if (b == 0xa0)
        return 0xf8f0;
    if (b >= 0xfd)
        return 0xf8f1 + b - 0xfd;
    if (left < 2)
        return ~0u;
    unsigned t = s[1];
    if (t < 0x40 || t == 0x7f || t > 0xfc)
        return ~0u;
    *used = 2;
    unsigned offset = (b - (b < 0xa0 ? 0x81 : 0xc1)) * 188 + t - (t < 0x7f ? 0x40 : 0x41);
    if (offset >= 8836 && offset <= 10715)
        return 0xe000 + offset - 8836;
    if (!jis[offset])
        return ~0u;
    return jis[offset];
}
// Only for code points already validated by decode_sjis. Even duplicate
// encodings in the double-byte table have the same original byte length.
static unsigned decoded_sjis_width(u32 cp) {
    return cp <= 0x80 || (cp >= 0xff61 && cp <= 0xff9f) || (cp >= 0xf8f0 && cp <= 0xf8f3) ? 1 : 2;
}
static unsigned encode_sjis(u32 cp, u8 *out) {
    if (cp <= 0x80) {
        out[0] = cp;
        return 1;
    }
    if (cp >= 0xff61 && cp <= 0xff9f) {
        out[0] = 0xa1 + cp - 0xff61;
        return 1;
    }
    if (cp >= 0xf8f0 && cp <= 0xf8f3) {
        out[0] = cp == 0xf8f0 ? 0xa0 : 0xfd + cp - 0xf8f1;
        return 1;
    }
    unsigned offset;
    if (cp >= 0xe000 && cp <= 0xe757)
        offset = 8836 + cp - 0xe000;
    else {
        unsigned lo = 0, hi = sizeof reverse_jis / sizeof *reverse_jis;
        while (lo < hi) {
            unsigned mid = (lo + hi) / 2;
            if (reverse_jis[mid].cp < cp)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo == sizeof reverse_jis / sizeof *reverse_jis || reverse_jis[lo].cp != cp)
            return 0;
        offset = reverse_jis[lo].pointer;
    }
    unsigned lead = offset / 188, trail = offset % 188;
    out[0] = lead + (lead < 31 ? 0x81 : 0xc1);
    out[1] = trail + (trail < 63 ? 0x40 : 0x41);
    return 2;
}
