// Read at most the count passed by the guest. In particular the byte
// following a final CP932 lead byte need not be mapped. Offsets count
// the caller's units (bytes for A, UTF-16 words for W).
static int text_units(u64 address, int count, int wide, u8 *dst, unsigned *n, u16 *offsets) {
    if ((!address && count) || count < -1 || count > (wide ? TextUnits : 2 * TextUnits))
        return error(87);
    unsigned at = 0, out = 0;
    while (count < 0 || at < (unsigned)count) {
        unsigned c = load(address + (at << wide), 1u << wide);
        if (!c && count == -1)
            break;
        if (out == TextUnits)
            return error(87);
        if (offsets)
            offsets[out] = at;
        if (!wide) {
            u8 pair[2] = {c, 0};
            int lead = (c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc);
            if (lead && (count < 0 || at + 1 < (unsigned)count))
                pair[1] = load(address + at + 1, 1);
            unsigned step;
            c = decode_sjis(pair, 2, &step);
            if (c > 0xffff)
                return error(1113);
            at += step;
        } else
            at++;
        encode(dst + 2 * out++, 2, c);
    }
    if (offsets)
        offsets[out] = at;
    for (unsigned i = 0; i < out;) {
        unsigned used;
        if (decode_utf16(dst + 2 * i, out - i, &used) > 0x10ffff)
            return error(1113);
        i += used;
    }
    *n = out;
    return 1;
}
#include "gdiwidth.h"
// The IBF1 raster samples in tools/font.c cross the baseline between
// rows 12 and 13. Text metrics describe this selected bitmap font.
static u64 bitmap_metrics(FontScale scale, u64 address, int wide) {
    if (!address)
        return error(87);
    if (!font_data)
        return error(50);
    u8 *p = access_at(address, wide ? 60 : 56, W);
    memset(p, 0, wide ? 60 : 56);
    unsigned first = little32(font_data + 8);
    unsigned last = little32(font_data + font_length - FontRecord);
    unsigned ave = font_advance(scale, little16(glyph('x') + 4));
    unsigned ascent = font_row(scale, 13);
    unsigned values[] = {scale.height,
                         ascent,
                         scale.height - ascent,
                         0,
                         0,
                         ave,
                         scale.width,
                         scale.style & FontBold ? 700u : 400u,
                         0,
                         96,
                         96};
    for (unsigned i = 0; i < 11; i++)
        encode(p + 4 * i, 4, values[i]);
    p += 44;
    unsigned unit = wide ? 2 : 1;
    encode(p, unit, first);
    encode(p + unit, unit, wide ? (last > 65535 ? 65535 : last) : 255);
    encode(p + 2 * unit, unit, '?');
    encode(p + 3 * unit, unit, ' ');
    p[4 * unit] = !!(scale.style & FontItalic);
    p[4 * unit + 1] = !!(scale.style & FontUnderline);
    p[4 * unit + 2] = !!(scale.style & FontStrike);
    p[4 * unit + 3] = 1;   // TMPF_FIXED_PITCH set = varying advances
    p[4 * unit + 4] = BitmapCharset; // SHIFTJIS_CHARSET
    return 1;
}
