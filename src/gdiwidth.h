// Both interfaces count units in the original string. A CP932 pair
// occupies two bytes and a UTF-16 supplementary scalar occupies two
// words. Never return a fit count between them.
static u64 bitmap_extent(FontScale scale, const u64 *a, int wide, int extended) {
    int length = a[2];
    u64 size = a[extended ? 6 : 3];
    if (!size || length < 0)
        return error(87);
    unsigned n;
    u8 text[TextUnits * 2];
    u16 offsets[TextUnits + 1];
    if (!text_units(a[1], length, wide, text, &n, extended ? offsets : 0))
        return 0;
    if (!font_data)
        fail("text needs --font IB16.ibf", MeasureText);
    u8 *out = access_at(size, 8, W);
    u8 *fit = extended && a[4] ? access_at(a[4], 4, W) : 0;
    u8 *dx = extended && length && a[5] ? access_at(a[5], 4u * length, W) : 0;
    unsigned advance = 0, count = 0;
    for (unsigned i = 0; i < n;) {
        unsigned step;
        u32 code = decode_utf16(text + 2 * i, n - i, &step);
        advance += font_advance(scale, little16(glyph(code) + 4));
        if (dx)
            for (unsigned j = offsets[i]; j < offsets[i + step]; ++j)
                encode(dx + 4 * j, 4, advance);
        i += step;
        if (fit && (int)advance <= (int)a[3])
            count = offsets[i];
    }
    if (fit)
        encode(fit, 4, count);
    encode(out, 4, advance);
    encode(out + 4, 4, n ? scale.height : 0);
    if (n)
        last_error = 0;
    return 1;
}
// The raster has integral distances in 0..64. Every one is exactly
// representable as binary32. Write the guest bits without changing FP state.
static u32 float_width(unsigned step) {
    if (!step)
        return 0;
    unsigned shift = 31u - __builtin_clz(step);
    return ((127u + shift) << 23) | ((step - (1u << shift)) << (23 - shift));
}
// Measure the actual columns covered by the selected glyph. Underline and
// strikeout decorate a run, independently of the shape of each character.
static void bitmap_abc(FontScale scale, const u8 *entry, unsigned advance, u8 *values) {
    scale.style &= FontBold | FontItalic;
    u64 columns = 0;
    if (entry)
        for (unsigned row = 0; row < scale.height; row++)
            columns |= font_ink(scale, entry, little16(entry + 4), advance, row);
    columns &= ~0ul >> (64 - advance);
    unsigned left = columns ? __builtin_ctzll(columns) : 0;
    unsigned end = columns ? 64u - __builtin_clzll(columns) : 0;
    values[0] = left;
    values[1] = end - left;
    values[2] = advance - end;
}
static u64 bitmap_widths(FontScale scale, const u64 *a, unsigned id) {
    int wide = id == ApiGetCharWidthW || id == ApiGetCharWidth32W || id == ApiGetCharWidthFloatW ||
               id == ApiGetCharABCWidthsFloatW || id == ApiGetCharABCWidthsW;
    int floating_abc = id == ApiGetCharABCWidthsFloatW || id == ApiGetCharABCWidthsFloatA;
    int abc = floating_abc || id == ApiGetCharABCWidthsA || id == ApiGetCharABCWidthsW;
    int fractional = floating_abc || id == ApiGetCharWidthFloatW || id == ApiGetCharWidthFloatA;
    u32 first = a[1], last = a[2];
    if (!a[3] || first > last || last > 65535)
        return error(87);
    // Stock raster faces can return integer ABC values on the reference
    // system. IB16 bearings are integral without rounding or hinting.
    if (!font_data || last - first >= TextUnits)
        return error(50);
    // Convert the entire range before touching caller memory. A missing
    // character takes the width of tmDefaultChar in this bitmap font.
    u8 widths[TextUnits][3];
    const u8 *fallback = find_glyph('?');
    for (unsigned k = first; k <= last; k++) {
        u32 cp = k;
        if (!wide) {
            u8 encoded[2] = {k > 255 ? k >> 8 : k, k};
            unsigned used;
            cp = decode_sjis(encoded, k > 255 ? 2 : 1, &used);
            if (k > 255 && (cp > 65535 || used != 2))
                return error(1113);
        }
        const u8 *entry = find_glyph(cp);
        if (!entry)
            entry = fallback;
        unsigned value = font_advance(scale, entry ? little16(entry + 4) : 16);
        if (abc)
            bitmap_abc(scale, entry, value, widths[k - first]);
        else
            widths[k - first][0] = value;
    }
    unsigned fields = abc ? 3 : 1;
    u8 *out = access_at(a[3], fields * 4 * (last - first + 1), W);
    for (unsigned k = 0; k <= last - first; k++)
        for (unsigned j = 0; j < fields; j++) {
            unsigned value = widths[k][j];
            encode(out + 4 * (k * fields + j), 4, fractional ? float_width(value) : value);
        }
    return 1;
}
enum { BitmapCharset = 128, DefaultCharset = 1 };
static u64 bitmap_charset(u64 signature, u32 reserved) {
    if (!font_data || reserved) {
        error(reserved ? 87 : 50);
        return DefaultCharset;
    }
    // FONTSIGNATURE carries TrueType coverage information only.
    if (signature)
        memset(access_at(signature, 24, W), 0, 24);
    return BitmapCharset;
}
