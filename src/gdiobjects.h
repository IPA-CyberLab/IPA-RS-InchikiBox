// Screen DCs belong to this process's windows.
// A memory DC created with a null source is tied to the creator thread.
static void retire_contexts(void) {
    for (unsigned i = 0; i < MemoryDCs; i++) {
        ContextDC *dc = memory_dc + i;
        if (dc->id && dc->owner && !(thread_memory & dc->owner))
            retire_dc(dc);
    }
}
static ContextDC *dc_by_id(u64 id) {
    if (!id)
        return 0;
    for (unsigned i = 0; i <= ChildLimit; i++)
        if (display_context[i] && id == display_context[i]->id)
            return display_context[i];
    for (unsigned i = 0; i < MemoryDCs; i++)
        if (memory_dc[i].id == id)
            return memory_dc + i;
    return 0;
}
static u64 pooled_dc(u64 source, unsigned kind, u64 target) {
    if (source && !dc_by_id(source))
        return error(InvalidHandle);
    for (unsigned i = 0; i < MemoryDCs; i++) {
        ContextDC *dc = memory_dc + i;
        if (dc->id)
            continue;
        init_dc(dc, kind ? ScreenWidth : 1, kind ? ScreenHeight : 1);
        if (!kind) {
            dc->bitmap = initial_bitmap(dc);
            *dc->bitmap = (Surface){.id = MonoPixel, .width = 1, .height = 1, .row = 2, .bits = 1};
            memset(stock_bits[i], 0, sizeof stock_bits[i]);
        }
        dc->kind = kind;
        dc->target = target;
        dc->owner = source ? 0 : 1u << running;
        return dc->id;
    }
    return error(8);
}
static u64 compatible_dc(u64 source) {
    return pooled_dc(source, DcOrdinary, 0);
}
static u64 desktop_dc(unsigned id, u64 hwnd, u64 handle) {
    retire_contexts();
    if (id == ApiGetDC)
        return pooled_dc(0, DcCommon, hwnd);
    ContextDC *dc = dc_by_id(handle);
    if (!dc || dc->kind != DcCommon || hwnd != dc->target)
        return error(InvalidHandle);
    if (dc->owner != (1u << running))
        return error(5);
    retire_dc(dc);
    return 1;
}
static u64 display_dc(unsigned id, const u64 *a) {
    unsigned unit = id == ApiCreateICA || id == ApiCreateDCA ? 1 : 2;
    if (!a[0] || a[2] || a[3])
        return error(50);
    const char *name = display_name(a[0], unit, "DISPLAY") ? "DISPLAY" : adapter_name;
    if (!display_name(a[0], unit, name) || (a[1] && !display_name(a[1], unit, name)))
        return error(50);
    unsigned kind = id == ApiCreateICA || id == ApiCreateICW ? DcInfo : DcCreated;
    return pooled_dc(0, kind, 0);
}
static u64 compatible_bitmap(ContextDC *dc, int width, int height) {
    if (!dc)
        return error(InvalidHandle);
    if (!width || !height)
        return MonoPixel;
    if (width < 0 || height < 0)
        return error(87);
    const Surface *src = dc->bitmap;
    Surface *b = allocate_bitmap(width, height,
                                 src                        ? src->bits
                                 : (dc->screen || dc->kind) ? AdapterDepth
                                                            : 1,
                                 src && src->dib, 0);
    return b ? b->id : error(8);
}
static u64 create_dib(const u64 *a) {
    if (a[0] && !dc_by_id(a[0]))
        return error(InvalidHandle);
    if (!a[1] || !a[3])
        return error(87);
    if ((u32)a[2] || a[4] || (u32)a[5])
        return error(50);
    const u8 *p = access_at(a[1], 40, R);
    int w = (int)decode(p + 4, 4), h = (int)decode(p + 8, 4);
    unsigned bits = decode(p + 14, 2);
    if (!h || w <= 0 || decode(p + 12, 2) != 1)
        return error(87);
    if (decode(p, 4) != 40 || (bits != 32 && bits != 24) || decode(p + 16, 4) || decode(p + 32, 4))
        return error(50);
    if (h < -2048 || h > 2048 || w > 2048)
        return error(8);
    access_at(a[3], 8, W);
    Surface *b = allocate_bitmap(w, h < 0 ? -h : h, bits, 1, h < 0);
    if (!b)
        return error(8);
    save(a[3], 8, dib_address(b));
    return b->id;
}
static u64 new_brush(u32 rgb) {
    if (rgb > 0xffffff)
        return error(50);
    for (unsigned i = 0; i < BrushSlots; i++) {
        if (colors[i].id)
            continue;
        colors[i] = (ColorBrush){.id = gdi_id(ObjBrush), .value = rgb};
        return colors[i].id;
    }
    return error(8);
}
static int uses_bitmap(Surface *b, ContextDC *except) {
    if (saved_selection(b->id, except))
        return 1;
    for (unsigned i = 0; i < MemoryDCs; i++)
        if (memory_dc + i != except && memory_dc[i].id && memory_dc[i].bitmap == b)
            return 1;
    return 0;
}
static u64 dc_bitmap(const ContextDC *dc) {
    return dc->bitmap ? dc->bitmap->id : MonoPixel;
}
static u64 select_gdi(ContextDC *dc, u64 id) {
    const LogicalFont *font = font_by_id(id);
    if (font) {
        u64 old = dc->font;
        dc->font = id;
        dc->scale = font->scale;
        return old;
    }
    if (brush_by_id(id)) {
        u64 old = dc->brush;
        dc->brush = id;
        return old;
    }
    Surface *b = surface_by_id(id);
    if (dc->screen || dc->kind || (!b && id != MonoPixel) || (b && uses_bitmap(b, dc)))
        return 0;
    // A device-dependent color bitmap must match this display's
    // 32-bit color format. A DIB section carries its own format.
    if (b && !b->dib && b->bits != 1 && b->bits != 32)
        return 0;
    u64 old = dc_bitmap(dc);
    dc->bitmap = b ? b : initial_bitmap(dc);
    dc->clip = full_clip(dc->bitmap->width, dc->bitmap->height);
    return old;
}
static u64 remove_gdi(u64 id) {
    if (!id || (issued_type(id) && saved_selection(id, 0)))
        return 0;
    const LogicalFont *font = font_by_id(id);
    if (font)
        return release_font(id, font);
    if (system_paint(id - PaletteBase) || id == MonoPixel ||
        (id >= WhiteBrush && id <= WhiteBrush + 5))
        return 1;
    Surface *b = surface_by_id(id);
    if (b) {
        if (uses_bitmap(b, 0))
            return 0;
        if (b->dib && reservation - dib_address(b) < b->committed)
            exclusive_bytes = 0;
        *b = (Surface){0};
        return 1;
    }
    for (unsigned i = 0; i < BrushSlots; i++) {
        if (colors[i].id != id)
            continue;
        for (unsigned j = 0; j <= ChildLimit; j++)
            if (display_context[j] && display_context[j]->brush == id)
                return 0;
        for (unsigned j = 0; j < MemoryDCs; j++)
            if (memory_dc[j].id && memory_dc[j].brush == id)
                return 0;
        colors[i].id = 0;
        return 1;
    }
    return 0;
}
// BITMAP, DIBSECTION and LOGBRUSH on both 64-bit guest ABIs.
static unsigned describe_gdi(u64 id, int size, u64 out) {
    const ColorBrush *c = brush_by_id(id);
    if (c) {
        if (!out)
            return 16;
        if (size < 16)
            return 0;
        u8 *p = access_at(out, 16, W);
        encode(p, 4, c->hollow);
        encode(p + 4, 4, c->value);
        encode(p + 8, 8, 0);
        return 16;
    }
    static const Surface pixel = {.width = 1, .height = 1, .row = 2, .bits = 1};
    const Surface *b = id == MonoPixel ? &pixel : surface_by_id(id);
    if (!b)
        return 0;
    if (!out)
        return 32;
    if (size < 32)
        return 0;
    unsigned result = size >= 104 && b->dib ? 104 : 32;
    u8 *p = access_at(out, result, W);
    memset(p, 0, result);
    encode(p + 4, 4, b->width);
    encode(p + 8, 4, b->height);
    encode(p + 12, 4, b->row);
    encode(p + 16, 2, 1);
    encode(p + 18, 2, b->bits);
    encode(p + 24, 8, dib_address(b));
    if (result == 104) {
        encode(p + 32, 4, 40);
        encode(p + 36, 4, b->width);
        encode(p + 40, 4, b->height);
        encode(p + 44, 2, 1);
        encode(p + 46, 2, b->bits);
        encode(p + 52, 4, b->row * b->height);
    }
    return result;
}
