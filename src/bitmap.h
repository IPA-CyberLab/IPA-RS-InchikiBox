// IBF1 is a non-executable bitmap resource. The desktop broker validates
// the whole fixed-width index before consuming any request.
enum { FontRecord = 38, TextUnits = 256 };
static const u8 *font_data;
static u64 font_length;
static u32 little16(const u8 *p) {
    return p[0] + 256u * p[1];
}
static u32 little32(const u8 *p) {
    return little16(p) | (little16(p + 2) << 16);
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
static const u8 *glyph(unsigned cp) {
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
static unsigned layout_string(const Message *msg, const u8 **sequence, unsigned *advance) {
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
        width += little16(entry + 4);
        if (sequence)
            sequence[count] = entry;
        count++;
    }
    *advance = width;
    return count;
}
typedef void (*PlacePixel)(void *arg, unsigned x, unsigned y, u32 color);
static inline void raster_string(Message *msg, unsigned w, unsigned h, PlacePixel put, void *arg) {
    const u8 *sequence[TextUnits];
    unsigned width;
    unsigned count = layout_string(msg, sequence, &width);
    if (msg->op == MeasureText) {
        msg->value = width | (16ul << 32);
        return;
    }
    long x = (int)msg->a, y = (int)msg->b;
    unsigned mode = msg->value >> 32;
    if (mode != 1 && mode != 2)
        fail("invalid GDI background mode", mode);
    for (unsigned i = 0; i < count; i++) {
        const u8 *g = sequence[i];
        unsigned advance = little16(g + 4);
        for (unsigned row = 0; row < 16; row++) {
            if (y + row < 0 || y + row >= h)
                continue;
            unsigned bits = little16(g + 6 + row * 2);
            for (unsigned col = 0; col < advance; col++) {
                if (x + col < 0 || x + col >= w)
                    continue;
                int ink = (bits >> col) & 1;
                if (!ink && mode == 1)
                    continue;
                u32 rgb = ink ? msg->c : (u32)msg->value;
                put(arg, x + col, y + row, rgb);
            }
        }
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
