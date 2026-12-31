// A draw can only see its DC and the outer clip granted by the broker.
// Clip coordinates in 64 bits, before using them as bitmap offsets.
typedef struct {
    int x, y, right, bottom;
} RasterBox;
static int raster_width(const ContextDC *dc) {
    return dc->bitmap ? dc->bitmap->width : dc->width;
}
static int raster_height(const ContextDC *dc) {
    return dc->bitmap ? dc->bitmap->height : dc->height;
}
static int raster_clip(const ContextDC *dc, RasterBox *r, long x, long y, long right, long bottom) {
    long x0 = 0, y0 = 0, x1 = raster_width(dc), y1 = raster_height(dc);
    if (dc->screen) {
        x0 = dc->visible & 4095;
        y0 = dc->visible >> 12 & 4095;
        x1 = dc->visible >> 24 & 4095;
        y1 = dc->visible >> 36 & 4095;
    }
    if (x < x0)
        x = x0;
    if (y < y0)
        y = y0;
    if (right > x1)
        right = x1;
    if (bottom > y1)
        bottom = y1;
    if (right <= x || bottom <= y)
        return 0;
    *r = (RasterBox){x, y, right, bottom};
    return 1;
}
typedef struct {
    ContextDC *dc;
    Surface local;
    const Surface *bits;
    const u8 *packed; // Read-only scan lines for the duration of one DIB call.
    int x, y;
} RasterArea;
static u32 read_color(const RasterArea *p, int x, int y) {
    if (p->packed) {
        const Surface *b = p->bits;
        unsigned row = b->top_down ? (unsigned)y : b->height - 1 - y;
        unsigned unit = b->bits / 8;
        return decode(p->packed + b->row * row + x * unit, unit);
    }
    return raw_pixel(p->bits, x - p->x, y - p->y);
}
static void write_color(const RasterArea *p, int x, int y, u32 value) {
    put_raw(p->bits, x - p->x, y - p->y, value);
}
// No guest code runs during the synchronous transfers below. The range is
// never exposed through a surface ID. Populate every byte before use.
// An input can alias the output even when the rectangles have different
// widths, so snapshot it before any mutation in that case.
typedef enum { UsePixels, SnapshotPixels, ReplacePixels } RasterAccess;
static int raster_area(RasterArea *p, ContextDC *dc, RasterBox r, unsigned *cursor,
                       RasterAccess access) {
    if (r.x < 0 || r.y < 0 || r.right <= r.x || r.bottom <= r.y || r.right > raster_width(dc) ||
        r.bottom > raster_height(dc) || r.right - r.x > 2048 || r.bottom - r.y > 2048 ||
        (!dc->screen && !dc->bitmap))
        return error(87);
    *p = (RasterArea){.dc = dc, .bits = dc->bitmap};
    if (!dc->screen && access != SnapshotPixels)
        return 1;
    unsigned w = r.right - r.x, h = r.bottom - r.y;
    unsigned bits = dc->screen ? 24 : 32;
    unsigned row = w * (bits / 8);
    if (!w || !h || h > PixelBytes / row || !pixel_range(cursor, row * h))
        return error(8);
    p->x = r.x;
    p->y = r.y;
    p->local = (Surface){
        .offset = *cursor, .width = w, .height = h, .bits = bits, .top_down = 1, .row = row};
    p->bits = &p->local;
    *cursor += row * h;
    // Only a complete overwrite may skip reading a window. Screen
    // writes still go through the broker's visibility and update masks.
    if (access == ReplacePixels)
        return 1;
    Blit region = {0, 0, r.x, r.y, w, h};
    ContextDC local = {.bitmap = &p->local};
    if (dc->screen)
        return screen_blt(&local, dc, &region, 0xcc, 0);
    memory_blt(&local, dc, &region, 0xcc, 0);
    return 1;
}
static int publish_area(RasterArea *p) {
    if (!p->dc->screen)
        return 1;
    Blit region = {p->x, p->y, 0, 0, p->local.width, p->local.height};
    ContextDC local = {.bitmap = &p->local};
    return screen_blt(p->dc, &local, &region, 0xcc, 0);
}
static int raster_cost(u64 pixels) {
    // Charge source sampling and the clipped output. Account before
    // allocating storage, reading any display pixels or changing the DIB.
    return pixels <= 16ul * 1024 * 1024 && debit(&instructions, 1 + pixels / 16);
}
