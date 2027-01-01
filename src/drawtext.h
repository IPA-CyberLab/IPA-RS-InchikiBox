// Realized IBF1 line metrics. Work in signed 64-bit coordinates until
// clipping, even for rectangles spanning the whole signed LONG range.
enum {
    DtCenter = 1,
    DtRight = 2,
    DtMiddle = 4,
    DtBottom = 8,
    DtWrap = 0x10,
    DtSingle = 0x20,
    DtTabs = 0x40,
    DtTabSize = 0x80,
    DtUnclipped = 0x100,
    DtLeading = 0x200,
    DtMeasure = 0x400,
    DtLiteral = 0x800,
    DtEdit = 0x2000,
    DtKeepWide = 0x80000,
    DtHide = 0x100000,
    DtUnderline = 0x200000
};
typedef struct {
    u32 scalar;
    u16 after;
    u8 width, mark;
} TextCell;
typedef struct {
    TextCell cells[TextUnits];
    unsigned count, flags, tab;
    FontScale scale;
    long left, top, right, bottom;
} TextBlock;

static void parse_lines(TextBlock *block, const u8 *raw, unsigned n, const u16 *offsets) {
    int marked = 0;
    for (unsigned i = 0; i < n;) {
        unsigned used;
        u32 cp = decode_utf16(raw + 2 * i, n - i, &used);
        i += used;
        if (cp == '&' && !(block->flags & DtLiteral)) {
            if (i == n || little16(raw + 2 * i) != '&') {
                marked = !(block->flags & DtHide);
                continue;
            }
            i++;
        }
        if (cp == '\r' || cp == '\n') {
            if (block->flags & DtSingle)
                cp = ' ';
            else {
                if (cp == '\r' && i < n && little16(raw + 2 * i) == '\n')
                    i++;
                cp = '\n';
            }
        } else if (cp == '\t' && !(block->flags & DtTabs))
            cp = ' ';
        unsigned width = cp == '\n' || cp == '\t' ? 0 : little16(glyph(cp) + 4);
        block->cells[block->count++] = (TextCell){cp, offsets[i], width, marked};
        marked = 0;
    }
}
static unsigned cell_step(const TextBlock *b, unsigned i, unsigned x) {
    return b->cells[i].scalar == '\t' ? b->tab - x % b->tab
                                      : font_advance(b->scale, b->cells[i].width);
}
typedef struct {
    unsigned first, end, next, width;
} TextLine;
static TextLine break_line(const TextBlock *b, unsigned start) {
    int wrap = (b->flags & (DtWrap | DtSingle)) == DtWrap;
    long room = b->right - b->left;
    unsigned x = 0;
    TextLine last = {0};
    for (unsigned i = start; i < b->count; i++) {
        const TextCell *c = b->cells + i;
        if (c->scalar == '\n')
            return (TextLine){start, i, i + 1, x};
        unsigned step = cell_step(b, i, x);
        if (wrap) {
            int space = c->scalar == ' ' || c->scalar == '\t';
            int wide = !(b->flags & DtKeepWide) && c->width == 16;
            if (space) {
                // The next line may itself start with a separator.
                // It remains a break opportunity before a long word.
                // A separator that fits contributes to the measured width.
                int fits = (long)x + step <= room;
                last = (TextLine){start, i + fits, i + 1, fits ? x + step : x};
            } else if (i > start && wide)
                last = (TextLine){start, i, i, x};
            if ((long)x + step > room && last.next)
                return last;
            if (wide)
                last = (TextLine){start, i + 1, i + 1, x + step};
        }
        x += step;
    }
    return (TextLine){start, b->count, b->count, x};
}
// Emit a span once per run between tab stops. The broker receives a
// self-contained copy of the text, colors and any smaller clipping box.
static int line_span(ContextDC *dc, const TextBlock *b, unsigned start, unsigned end, long x,
                     long y, unsigned width) {
    unsigned height = b->scale.height;
    if (!width || x >= 0x7fffffff || y >= 0x7fffffff || x + width <= 0 || y + height <= 0)
        return 1;
    long l = 0, t = 0, r = width, d = height;
    if (!(b->flags & DtUnclipped)) {
        if (b->left > x)
            l = b->left - x;
        if (b->top > y)
            t = b->top - y;
        if (b->right < x + width)
            r = b->right - x;
        if (b->bottom < y + height)
            d = b->bottom - y;
        if (r <= l || d <= t)
            return 1;
    }
    if (!(b->flags & DtUnderline)) {
        Message m = {.op = PaintText,
                     .a = x,
                     .b = y,
                     .c = dc->foreground,
                     .value = dc->background | ((u64)dc->mode << 32)};
        for (unsigned i = start; i < end; i++) {
            u32 cp = b->cells[i].scalar;
            if (cp > 0xffff) {
                cp -= 0x10000;
                encode(m.data + m.n, 2, 0xd800 + (cp >> 10));
                m.n += 2;
                cp = 0xdc00 + (cp & 1023);
            }
            encode(m.data + m.n, 2, cp);
            m.n += 2;
        }
        if (l || t || r != width || d != height) {
            m.op = BoundedText;
            encode(m.data + m.n, 2, l);
            encode(m.data + m.n + 2, 2, t);
            encode(m.data + m.n + 4, 2, r);
            encode(m.data + m.n + 6, 2, d);
            m.n += TextClipBytes;
        }
        if (!dc_text_run(dc, &m))
            return 0;
    }
    unsigned underline = font_underline(b->scale);
    if (t <= underline && d > underline) {
        ColorBrush pen = {.value = dc->foreground};
        long p = 0;
        for (unsigned i = start; i < end; i++) {
            long q = p + font_advance(b->scale, b->cells[i].width);
            long a = p < l ? l : p, z = q > r ? r : q;
            if (b->cells[i].mark && z > a && !brush_area(dc, x + a, y + underline, z - a, 1, &pen))
                return 0;
            p = q;
        }
    }
    return 1;
}
static int paint_line(ContextDC *dc, const TextBlock *b, TextLine line, long y) {
    long x = b->left;
    long extra = b->right - x - line.width;
    if (b->flags & DtCenter)
        x += extra / 2;
    else if (b->flags & DtRight)
        x += extra;
    unsigned first = line.first, pos = 0, left = 0;
    for (unsigned i = first; i < line.end; i++) {
        if (b->cells[i].scalar == '\t') {
            if (!line_span(dc, b, first, i, x + left, y, pos - left))
                return 0;
            pos += cell_step(b, i, pos);
            left = pos;
            first = i + 1;
        } else
            pos += font_advance(b->scale, b->cells[i].width);
    }
    return line_span(dc, b, first, line.end, x + left, y, pos - left);
}
static u64 formatted_text(ContextDC *dc, const u64 *a, int wide, int extended) {
    unsigned flags = a[4], tabs = 8;
    u64 params = extended ? a[5] : 0;
    int left = 0, right = 0;
    if (!a[3])
        return error(87);
    if (params) {
        if (load(params, 4) != 20)
            return error(87);
        const u8 *p = access_at(params, 20, R | W);
        if (flags & DtTabSize)
            tabs = little32(p + 4);
        left = little32(p + 8);
        right = little32(p + 12);
    } else if (!extended && (flags & DtTabSize)) {
        tabs = flags >> 8 & 255;
        flags &= ~0xff00u;
    }
    if (flags & ~(DtCenter | DtRight | DtMiddle | DtBottom | DtWrap | DtSingle | DtTabs |
                  DtTabSize | DtUnclipped | DtLeading | DtMeasure | DtLiteral | DtEdit |
                  DtKeepWide | DtHide | DtUnderline))
        return error(50);
    if (!font_data)
        return error(50);
    if (tabs > 255 || left < 0 || right < 0)
        return error(87);
    const u8 *r = access_at(a[3], 16, R);
    long x = (int)little32(r), y = (int)little32(r + 4);
    TextBlock b = {.left = x + left,
                   .right = (long)(int)little32(r + 8) - right,
                   .top = y,
                   .bottom = (int)little32(r + 12),
                   .flags = flags,
                   .scale = dc->scale,
                   .tab = (tabs ? tabs : 8) * font_advance(dc->scale, little16(glyph('x') + 4))};
    u8 raw[2 * TextUnits];
    u16 offsets[TextUnits + 1];
    unsigned n;
    if (!text_units(a[1], (int)a[2], wide, raw, &n, offsets))
        return 0;
    // An explicit count of zero leaves both caller structures alone.
    if (!(int)a[2])
        return wide;
    parse_lines(&b, raw, n, offsets);
    unsigned height = b.scale.height;
    if (flags & DtSingle) {
        if (flags & DtMiddle)
            y += (b.bottom - y - height) / 2;
        else if (flags & DtBottom)
            y = b.bottom - height;
    }
    unsigned limit = 0, drawn = 0;
    // CR/LF pairs are already folded. The last hard break starts
    // one more (empty) line. A soft break does not.
    int empty = b.count ? b.cells[b.count - 1].scalar == '\n' : !!(flags & DtSingle);
    for (unsigned at = 0; at < b.count || empty;) {
        if (!(flags & (DtMeasure | DtUnclipped)) &&
            (y > b.bottom || ((flags & DtEdit) && y + height > b.bottom)))
            break;
        if (at == b.count) {
            y += height;
            break;
        }
        TextLine line = break_line(&b, at);
        if (line.width > limit)
            limit = line.width;
        if (!(flags & DtMeasure) && !paint_line(dc, &b, line, y))
            return 0;
        at = line.next;
        y += height;
        drawn = at == b.count ? offsets[n] : b.cells[at - 1].after;
    }
    if (flags & DtMeasure) {
        long edge = x + left + right + limit;
        if (edge > 0x7fffffff || y > 0x7fffffff || y < -0x80000000l)
            return error(534);
        save(a[3] + 8, 8, (u32)edge | ((u64)(u32)y << 32));
    }
    if (params)
        save(params + 16, 4, drawn);
    if (limit)
        last_error = 0;
    return !n && !(flags & DtSingle) ? 1 : (u32)(y - b.top);
}
