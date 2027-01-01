// Only pixel sizes and synthetic decorations cross the drawing boundary.
// A normal raster character is 8 or 16 columns wide and 16 rows tall.
typedef struct {
    u8 width, height, style;
} FontScale;
enum {
    FontBold = 1,
    FontItalic = 2,
    FontUnderline = 4,
    FontStrike = 8,
    FontStyles = 15,
    FontPixels = 64,
    ScaledText = 0x1004,
    ScaledTail = TextClipBytes + 4
};
static const FontScale standard_scale = {16, 16, 0};
static int custom_scale(FontScale s) {
    return s.width != 16 || s.height != 16 || s.style;
}
static unsigned font_advance(FontScale s, unsigned natural) {
    return natural == 16 ? s.width : (s.width + 1u) / 2;
}
static unsigned font_row(FontScale s, unsigned row) {
    return (row * s.height + 8) / 16;
}
static unsigned font_underline(FontScale s) {
    unsigned line = font_row(s, 14);
    return line < s.height ? line : s.height - 1u;
}
// The clip is relative to the first pixel of the run. It only reduces
// the destination area of that run and never changes the window clip.
static int valid_scaled_text(const u8 *p, unsigned units) {
    unsigned left = little16(p), top = little16(p + 2), right = little16(p + 4),
             bottom = little16(p + 6);
    return p[8] && p[8] <= FontPixels && p[9] && p[9] <= FontPixels && !(p[10] & ~FontStyles) &&
           !p[11] && left < right && right <= units * p[8] && top < bottom && bottom <= p[9];
}
// Synthetic decorations work on the local raster, never on host fonts.
// Center samples avoid systematic left/top bias when downsampling.
static u64 font_ink(FontScale s, const u8 *glyph_data, unsigned natural, unsigned advance,
                    unsigned row) {
    if (((s.style & FontUnderline) && row == font_underline(s)) ||
        ((s.style & FontStrike) && row == s.height / 2u))
        return ~0ul;
    unsigned source = ((2 * row + 1) * 8) / s.height;
    unsigned bits = little16(glyph_data + 6 + source * 2);
    if (s.style & FontBold)
        bits |= bits << 1;
    if (s.style & FontItalic)
        bits <<= (15 - source) / 5;
    if (natural == advance)
        return bits;
    u64 result = 0;
    for (unsigned i = 0; i < advance; i++) {
        unsigned col = ((2 * i + 1) * natural) / (2 * advance);
        if (bits & (1u << col))
            result |= 1ul << i;
    }
    return result;
}
