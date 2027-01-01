// Raster coordinates are sign-extended before additional arithmetic.
// Clip the destination first. Do not read past the source surface.
typedef struct {
    int dx, dy, sx, sy, w, h;
} Blit;
static int clip_transfer(Blit *r, long dx, long dy, long w, long h, long sx, long sy, unsigned dw,
                         unsigned dh, unsigned sw, unsigned sh) {
    if (w < 0 || h < 0)
        return -1;
    if (dx < 0) {
        w += dx;
        sx -= dx;
        dx = 0;
    }
    if (dy < 0) {
        h += dy;
        sy -= dy;
        dy = 0;
    }
    if (dx + w > dw)
        w = dw - dx;
    if (dy + h > dh)
        h = dh - dy;
    if (w <= 0 || h <= 0)
        return 0;
    if (sw && (sx < 0 || sy < 0 || sx + w > sw || sy + h > sh))
        return -1;
    *r = (Blit){dx, dy, sw ? sx : 0, sw ? sy : 0, w, h};
    return 1;
}
static int dc_visible(ContextDC *dc, u32 x, u32 y) {
    if (dc->screen && dc->clip >> 48 == 3) {
        Message m = {.op = Pixel, .view = dc->screen - 1, .a = x, .b = y};
        return rpc(&m) != 0xffffffffu;
    }
    return x >= (dc->clip & 4095) && x < (dc->clip >> 24 & 4095) && y >= (dc->clip >> 12 & 4095) &&
           y < (dc->clip >> 36 & 4095);
}
static void surface_ink(void *arg, unsigned x, unsigned y, u32 rgb) {
    put_raw(arg, x, y, reverse_rgb(rgb));
}
static u64 dc_text_run(ContextDC *dc, Message *m) {
    if (m->n && custom_scale(dc->scale))
        scale_draw(m, dc->scale);
    if (dc->screen)
        return record_draw(dc, m);
    Surface *b = dc->bitmap;
    if (!b)
        return error(50);
    raster_string(m, b->width, b->height, surface_ink, b);
    return m->value;
}
enum { TaUpdate = 1, TaRight = 2, TaCenter = 6, TaBottom = 8, TaBaseline = 24 };
static u32 set_text_align(ContextDC *dc, u32 flags) {
    if ((flags & ~31u) || (flags & TaCenter) == 4 || (flags & TaBaseline) == 16) {
        error(flags & ~31u ? 50 : 87);
        return 0xffffffffu;
    }
    u32 old = dc->alignment;
    dc->alignment = flags;
    return old;
}
typedef struct {
    long x, y, next;
} TextOrigin;
// Horizontal IB16 layout. Keep the drawing origin and the next reference
// point distinct. An origin outside LONG can still be harmlessly clipped.
static int text_origin(ContextDC *dc, int x, int y, long width, TextOrigin *out) {
    unsigned flags = dc->alignment, horizontal = flags & TaCenter, vertical = flags & TaBaseline;
    long ref = flags & TaUpdate ? dc->current_x : x;
    long top = flags & TaUpdate ? dc->current_y : y;
    long left = ref, next = dc->current_x;
    if (horizontal == TaRight)
        left -= width;
    else if (horizontal == TaCenter)
        left -= width / 2;
    if (vertical == TaBaseline)
        top -= font_row(dc->scale, 13);
    else if (vertical == TaBottom)
        top -= dc->scale.height;
    if (flags & TaUpdate) {
        if (horizontal != TaCenter)
            next = horizontal == TaRight ? left : ref + width;
        if ((int)next != next)
            return error(534);
    }
    *out = (TextOrigin){left, top, next};
    return 1;
}
static u64 dc_text(ContextDC *dc, const u64 *a, int wide) {
    int length = a[4];
    if (length < 0)
        return error(87);
    Message m = {.op = PaintText,
                 .a = a[1],
                 .b = a[2],
                 .c = dc->foreground,
                 .value = dc->background | ((u64)dc->mode << 32),
                 .n = 0};
    unsigned n;
    if (!text_units(a[3], length, wide, m.data, &n, 0))
        return 0;
    m.n = 2 * n;
    if (!font_data)
        fail("text needs --font IB16.ibf", m.op);
    if (!dc->alignment)
        return dc_text_run(dc, &m);
    unsigned width = 0;
    if (dc->alignment & (TaUpdate | TaCenter))
        layout_font_string(&m, 0, &width, dc->scale);
    TextOrigin origin;
    if (!text_origin(dc, a[1], a[2], width, &origin))
        return 0;
    if ((int)origin.x == origin.x && (int)origin.y == origin.y) {
        m.a = origin.x;
        m.b = origin.y;
        if (!dc_text_run(dc, &m))
            return 0;
    } else if (!dc->screen && !dc->bitmap)
        return error(50);
    dc->current_x = origin.next;
    return 1;
}
static int brush_area(ContextDC *dc, long x, long y, long w, long h, const ColorBrush *brush) {
    if (!brush)
        return 0;
    if (brush->hollow)
        return 1;
    if (dc->screen) {
        Message m = {.op = Rectangle,
                     .a = x,
                     .b = y,
                     .c = x + w,
                     .value = brush->value | ((u64)(y + h) << 32)};
        return record_draw(dc, &m);
    }
    Surface *b = dc->bitmap;
    if (!b)
        return error(50);
    Blit r;
    int status = clip_transfer(&r, x, y, w, h, 0, 0, b->width, b->height, 0, 0);
    if (status <= 0)
        return status == 0;
    u32 value = reverse_rgb(brush->value);
    for (int j = 0; j < r.h; j++)
        for (int i = 0; i < r.w; i++)
            put_raw(b, r.dx + i, r.dy + j, value);
    return 1;
}
static u32 dc_pixel(ContextDC *dc, unsigned x, unsigned y, u32 color, unsigned id) {
    u32 bad = id == ApiSetPixelV ? 0 : 0xffffffffu;
    if (!dc_visible(dc, x, y))
        return bad;
    if (id == ApiGetPixel) {
        if (dc->screen) {
            Message m = {.op = Pixel, .view = dc->screen - 1, .a = x, .b = y};
            flush_draw();
            return rpc(&m);
        }
        return dc->bitmap ? reverse_rgb(raw_pixel(dc->bitmap, x, y)) : bad;
    }
    if (color > 0xffffff)
        return bad;
    if (dc->screen) {
        ColorBrush pen = {.value = color};
        if (!brush_area(dc, x, y, 1, 1, &pen))
            return bad;
    } else {
        if (!dc->bitmap)
            return bad;
        put_raw(dc->bitmap, x, y, reverse_rgb(color));
        color = reverse_rgb(raw_pixel(dc->bitmap, x, y));
    }
    return id == ApiSetPixelV ? 1 : color;
}
static u32 bitmap_color(const ContextDC *dst, const ContextDC *src, u32 raw) {
    if (src->bitmap->bits == 1 && dst->bitmap->bits != 1)
        return reverse_rgb(raw ? dst->background : dst->foreground);
    if (src->bitmap->bits != 1 && dst->bitmap->bits == 1)
        return reverse_rgb(raw) == src->background ? 0xffffff : 0;
    return raw;
}
static void memory_blt(ContextDC *dst, ContextDC *src, const Blit *r, unsigned op, u32 pat) {
    Surface *out = dst->bitmap;
    // Read in memmove order for a source that overlaps its destination.
    int up = dst == src && r->dy > r->sy;
    int back = dst == src && r->dy == r->sy && r->dx > r->sx;
    for (int y = 0; y < r->h; y++) {
        int j = up ? r->h - 1 - y : y;
        for (int x = 0; x < r->w; x++) {
            int i = back ? r->w - 1 - x : x;
            unsigned xx = r->dx + i, yy = r->dy + j;
            u32 operand =
                src ? bitmap_color(dst, src, raw_pixel(src->bitmap, r->sx + i, r->sy + j)) : 0;
            u32 old = raw_pixel(out, xx, yy);
            put_raw(out, xx, yy, apply_rop(op, pat, operand, old));
        }
    }
}
static int screen_blt(ContextDC *dst, ContextDC *src, const Blit *r, unsigned op, u32 pat) {
    if (running != window.owner)
        return error(5);
    flush_draw();
    int writing = !!dst->screen;
    if (writing && src && src->screen && dst != src)
        return error(50);
    unsigned view = (writing ? dst : src)->screen - 1;
    // Reading may ignore an update hole, never the outer client clip.
    if (src && src->screen &&
        (!within_region(src->visible, r->sx, r->sy) ||
         !within_region(src->visible, r->sx + r->w - 1, r->sy + r->h - 1)))
        return error(87);
    if (writing && (!src || src->screen)) {
        Message m = {.op = BlitWithin,
                     .view = view,
                     .a = r->dx,
                     .b = r->dy,
                     .c = r->w | (r->h << 16),
                     .value = op | ((u64)pat << 8) | ((u64)r->sx << 32) | ((u64)r->sy << 48)};
        return rpc(&m) == (unsigned)r->w * r->h;
    }
    Message m = {.view = view};
    unsigned line = r->w * 3, chunk = FileBytes / line;
    if (!chunk)
        return error(50);
    for (int off = 0; off < r->h;) {
        unsigned rows = r->h - off;
        if (rows > chunk)
            rows = chunk;
        m.op = writing ? BlitWrite : BlitRead;
        m.a = writing ? r->dx : r->sx;
        m.b = (writing ? r->dy : r->sy) + off;
        m.c = r->w | (rows << 16);
        m.n = line * rows;
        m.value = writing ? op | ((u64)pat << 8) : 0;
        if (writing) {
            for (unsigned j = 0; j < rows; j++)
                for (int i = 0; i < r->w; i++) {
                    u32 s = raw_pixel(src->bitmap, r->sx + i, r->sy + off + j);
                    if (src->bitmap->bits == 1)
                        s = reverse_rgb(s ? dst->background : dst->foreground);
                    encode(m.data + line * j + 3 * i, 3, s);
                }
        }
        if (rpc(&m) != rows * r->w || m.n != (writing ? 0 : rows * line))
            fail("incomplete screen transfer", off);
        if (!writing) {
            for (unsigned j = 0; j < rows; j++)
                for (int i = 0; i < r->w; i++) {
                    u32 s = decode(m.data + line * j + 3 * i, 3);
                    if (dst->bitmap->bits == 1)
                        s = reverse_rgb(s) == src->background ? 0xffffff : 0;
                    unsigned x = r->dx + i, y = r->dy + off + j;
                    u32 d = raw_pixel(dst->bitmap, x, y);
                    put_raw(dst->bitmap, x, y, apply_rop(op, pat, s, d));
                }
        }
        off += rows;
    }
    return 1;
}
static u64 transfer_dc(ContextDC *dst, const u64 *a, int pattern) {
    u32 code = a[pattern ? 5 : 8];
    if (code >> 24)
        return error(50);
    unsigned op = code >> 16;
    ContextDC *src = 0;
    if (needs_source(op)) {
        if (pattern || !(src = dc_by_id(a[5])))
            return error(87);
        if (!src->screen && !src->bitmap)
            return error(50);
    }
    if (!dst->screen && !dst->bitmap)
        return error(50);
    const ColorBrush *brush = brush_by_id(dst->brush);
    if (needs_pattern(op) && (!brush || brush->hollow))
        return error(50);
    Blit r;
    int status = clip_transfer(&r, (int)a[1], (int)a[2], (int)a[3], (int)a[4], src ? (int)a[6] : 0,
                               src ? (int)a[7] : 0, dst->bitmap ? dst->bitmap->width : dst->width,
                               dst->bitmap ? dst->bitmap->height : dst->height,
                               !src          ? 0
                               : src->bitmap ? src->bitmap->width
                                             : src->width,
                               !src          ? 0
                               : src->bitmap ? src->bitmap->height
                                             : src->height);
    if (status < 0)
        return error(87);
    if (!status)
        return 1;
    if (op == 0xf0)
        return brush_area(dst, r.dx, r.dy, r.w, r.h, brush);
    u32 pat = brush ? reverse_rgb(brush->value) : 0;
    if (dst->screen || (src && src->screen))
        return screen_blt(dst, src, &r, op, pat);
    memory_blt(dst, src, &r, op, pat);
    return 1;
}
