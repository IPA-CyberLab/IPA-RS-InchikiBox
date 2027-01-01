// IBF1 is a non-executable bitmap resource. The desktop broker validates
// the whole fixed-width index before consuming any request.
enum { FontRecord = 38, TextUnits = 256 };
// Private RenderList records, outside the top-level request namespace.
// BoundedText has 4 offsets relative to the text origin. They can
// further restrict the active paint clip, never replace it.
enum { BoundedText = 0x1001, EditText = 0x1002, TextClipBytes = 8 };
static const u8 *font_data;
static u64 font_length;
static u32 little16(const u8 *p) {
    return p[0] + 256u * p[1];
}
static u32 little32(const u8 *p) {
    return little16(p) | (little16(p + 2) << 16);
}
#include "fontstyle.h"
static int valid_text_clip(const u8 *p) {
    unsigned left = little16(p), top = little16(p + 2);
    unsigned right = little16(p + 4), bottom = little16(p + 6);
    return left < right && right <= TextUnits * 16 && top < bottom && bottom <= 16;
}
static void validate_font(void) {
    if (!font_data)
        return;
    if (font_length < 8 || little32(font_data) != 0x31464249 || !little32(font_data + 4) ||
        font_length != 8ul + FontRecord * (u64)little32(font_data + 4))
        fail("IBF1 header or length", font_length);
    u32 last = 0;
    for (u64 off = 8; off < font_length; off += FontRecord) {
        const u8 *p = font_data + off;
        unsigned cp = little32(p), width = little16(p + 4);
        if ((off > 8 && cp <= last) || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff) ||
            (width != 8 && width != 16))
            fail("IBF1 record", off);
        last = cp;
    }
}
static const u8 *find_glyph(unsigned cp) {
    unsigned first = 0, end = little32(font_data + 4);
    while (first < end) {
        unsigned i = (end + first) / 2;
        const u8 *p = font_data + 8 + i * FontRecord;
        unsigned code = little32(p);
        if (cp < code)
            end = i;
        else if (cp > code)
            first = i + 1;
        else
            return p;
    }
    return 0;
}
static const u8 *glyph(unsigned cp) {
    const u8 *found = find_glyph(cp);
    if (found)
        return found;
    // A visible missing-glyph box, independent of font coverage. Keep the
    // original Unicode value in the guest's text and on disk.
    static u8 box[FontRecord] = {[4] = 16};
    if (!box[8]) {
        for (unsigned row = 1; row < 15; row++) {
            box[6 + 2 * row] = row == 1 || row == 14 ? 0xfe : 0x02;
            box[7 + 2 * row] = row == 1 || row == 14 ? 0x7f : 0x40;
        }
        say("inchiki: missing IBF1 glyph, drawing box\n");
    }
    return box;
}
#include "editpitch.h"
static unsigned layout_font_string(const Message *msg, const u8 **sequence, unsigned *advance,
                                   FontScale scale) {
    if (!font_data)
        fail("text needs --font IB16.ibf", msg->op);
    if (msg->n > TextUnits * 2 || msg->n % 2)
        fail("invalid GDI text length", msg->n);
    unsigned count = 0, width = 0;
    for (unsigned i = 0; i < msg->n; i += 2) {
        unsigned cp = little16(msg->data + i);
        if (cp >= 0xd800 && cp < 0xdc00) {
            if (i + 4 > msg->n)
                fail("incomplete UTF-16", cp);
            i += 2;
            unsigned low = little16(msg->data + i);
            if (low < 0xdc00 || low > 0xdfff)
                fail("invalid UTF-16", cp);
            cp = 0x10000 + ((cp - 0xd800) << 10) + low - 0xdc00;
        } else if (cp >= 0xdc00 && cp <= 0xdfff)
            fail("unpaired UTF-16", cp);
        const u8 *entry = glyph(cp);
        width += msg->op == EditText ? edit_pitch(entry) : font_advance(scale, little16(entry + 4));
        if (sequence)
            sequence[count] = entry;
        count++;
    }
    *advance = width;
    return count;
}
static unsigned layout_string(const Message *msg, const u8 **sequence, unsigned *advance) {
    return layout_font_string(msg, sequence, advance, standard_scale);
}
typedef void (*PlacePixel)(void *arg, unsigned x, unsigned y, u32 color);
static inline void raster_string(Message *msg, unsigned w, unsigned h, PlacePixel put, void *arg) {
    const u8 *sequence[TextUnits];
    unsigned width;
    unsigned left = 0, top = 0, right = TextUnits * 16, bottom = 16;
    FontScale scale = standard_scale;
    int scaled = msg->op == ScaledText;
    if (msg->op == BoundedText || scaled) {
        unsigned tail = scaled ? ScaledTail : TextClipBytes;
        if (msg->n <= tail || msg->n > tail + TextUnits * 2 || msg->n % 2)
            fail("bounded text size", msg->n);
        msg->n -= tail;
        const u8 *p = msg->data + msg->n;
        if (scaled) {
            if (!valid_scaled_text(p, msg->n / 2))
                fail("bad font dimensions or clip", msg->n);
            scale = (FontScale){p[8], p[9], p[10]};
        } else if (!valid_text_clip(p))
            fail("bad text clip", msg->n);
        left = little16(p);
        top = little16(p + 2);
        right = little16(p + 4);
        bottom = little16(p + 6);
    }
    unsigned count = layout_font_string(msg, sequence, &width, scale);
    if (msg->op == MeasureText) {
        msg->value = width | (16ul << 32);
        return;
    }
    long x = (int)msg->a, y = (int)msg->b;
    unsigned mode = msg->value >> 32;
    if (mode != 1 && mode != 2)
        fail("invalid GDI background mode", mode);
    unsigned offset = 0;
    for (unsigned i = 0; i < count && offset < right; i++) {
        const u8 *g = sequence[i];
        unsigned natural = little16(g + 4);
        unsigned advance = msg->op == EditText ? edit_pitch(g) : font_advance(scale, natural);
        EditInk cell = {0};
        if (!scaled && advance != natural)
            cell = edit_ink(g, advance);
        unsigned begin = left > offset ? left - offset : 0;
        unsigned end = right - offset < advance ? right - offset : advance;
        for (unsigned row = top; begin < end && x < w && x + end > 0 && row < bottom; row++) {
            if (y + row < 0 || y + row >= h)
                continue;
            u64 bits =
                scaled ? font_ink(scale, g, natural, advance, row) : little16(g + 6 + row * 2);
            if (!scaled && advance != natural)
                bits = edit_bits(cell, bits);
            for (unsigned col = begin; col < end; col++) {
                if (x + col < 0 || x + col >= w)
                    continue;
                int ink = (bits >> col) & 1;
                if (!ink && mode == 1)
                    continue;
                u32 rgb = ink ? msg->c : (u32)msg->value;
                put(arg, x + col, y + row, rgb);
            }
        }
        offset += advance;
        x += advance;
    }
    msg->value = 1;
}
typedef struct {
    unsigned owner;
    PaintArea *area;
} InkTarget;
static void window_ink(void *arg, unsigned x, unsigned y, u32 rgb) {
    InkTarget *dest = arg;
    if (visible_pixel(dest->owner, dest->area, x, y))
        encode(area_pixel(dest->owner, dest->area, x, y), 3, rgb);
}
static void draw_string(unsigned owner, PaintArea *area, Message *msg) {
    InkTarget target = {owner, area};
    raster_string(msg, area->painting ? area->w : client_width(owner),
                  area->painting ? area->h : client_height(owner), window_ink, &target);
}
