// DC attributes and graphics object identity in the interpreter process.
// Stock objects are shared locally, issued handles never recycle.
enum {
    DcOrdinary = 0,
    DcCommon,
    DcCreated,
    DcInfo,
    AdapterDepth = 32,
    AdapterRefresh = 0,
    BrushSlots = 32,
    MemoryDCs = 8,
    WhiteBrush = 0x13800100,
    MonoPixel = 0x13800008,
    ObjBrush = 2,
    ObjDC = 3,
    ObjFont = 6,
    ObjBitmap = 7,
    ObjMemory = 10
};
typedef struct {
    u64 id, clip;
    u32 foreground, background, mode, stretch;
    int brush_x, brush_y;
    int current_x, current_y;
    u32 alignment;
    u64 brush, font;
    FontScale scale;
    Surface *bitmap;
    unsigned owner, screen, width, height, restricted, kind, saved;
    u64 target;
    u64 visible;
} ContextDC;
static const char adapter_name[] = "\\\\.\\DISPLAY1";
static int display_name(u64 in, unsigned unit, const char *expected) {
    for (unsigned i = 0;; ++i) {
        if (fold_path(load(in + i * unit, unit)) != fold_path(expected[i]))
            return 0;
        if (!expected[i])
            return 1;
    }
}
// Only live per-window display DCs have a screen index. The desktop
// device has dimensions but no screen index, pixels or RPC target.
static ContextDC *display_context[ChildLimit + 1];
#include "syscolors.h"
static ColorBrush colors[BrushSlots];
static const ColorBrush system_colors[] = {
    {WhiteBrush, 0xffffff, 0},     {WhiteBrush + 1, 0xc0c0c0, 0}, {WhiteBrush + 2, 0x808080, 0},
    {WhiteBrush + 3, 0x404040, 0}, {WhiteBrush + 4, 0, 0},        {WhiteBrush + 5, 0, 1}};
static ContextDC memory_dc[MemoryDCs];
// The handle for the initial 1 x 1 monochrome surface is a stock
// object. Backing bits are private to each live memory DC and are
// never part of the guest-addressable DIB mapping.
static Surface stock_bitmap[MemoryDCs];
static u8 stock_bits[MemoryDCs][2];
static Surface *initial_bitmap(const ContextDC *dc) {
    return stock_bitmap + (dc - memory_dc);
}
static u32 issued_gdi[8];
static u64 gdi_id(unsigned type) {
    if (issued_gdi[type] >= 0x100000)
        fail("GDI handle range", type);
    return 0x12000000u + (type << 20) + issued_gdi[type]++;
}
// A retired handle can retain a type tag. This query grants no rights.
static u32 issued_type(u64 id) {
    if (id - 0x12000000u >= 0x800000)
        return 0;
    unsigned type = (id >> 20) & 7;
    return (id & 0xfffff) < issued_gdi[type] ? type : 0;
}
#include "fontobjects.h"
static u64 full_clip(unsigned w, unsigned h) {
    return (2ul << 48) | ((u64)w << 24) | ((u64)h << 36);
}
static void init_dc(ContextDC *dc, unsigned w, unsigned h) {
    *dc = (ContextDC){.id = gdi_id(ObjDC),
                      .clip = full_clip(w, h),
                      .background = 0xffffff,
                      .mode = 2,
                      .stretch = 1,
                      .brush = WhiteBrush,
                      .font = SystemFont,
                      .scale = standard_scale};
}
static const ColorBrush *brush_by_id(u64 id) {
    const ColorBrush *paint = system_paint(id - PaletteBase);
    if (paint)
        return paint;
    if (id >= WhiteBrush && id < WhiteBrush + sizeof system_colors / sizeof *system_colors)
        return system_colors + (id - WhiteBrush);
    for (unsigned i = 0; id && i < BrushSlots; i++)
        if (colors[i].id == id)
            return colors + i;
    return 0;
}
static Surface *surface_by_id(u64 id) {
    for (unsigned i = 0; id && i < BitmapCount; i++)
        if (bitmaps[i].id == id)
            return bitmaps + i;
    return 0;
}
#include "dcsave.h"
// A private HICON owns its pixels independently of the caller's guest
// arrays / HBITMAPs. Its live span shares the private pixel budget
// without inheriting a guest DIB address or using a bitmap handle.
enum { IconSlots = 16, IconEdge = 64, BadIcon = 1414 };
typedef struct {
    u64 id;
    unsigned width, height, bits, alpha, mask_only;
    unsigned offset, committed;
} PrivateIcon;
static PrivateIcon private_icons[IconSlots];
// COM objects with variable-sized data reserve pages in this same
// worker-private budget. Only a live DIB ever grants guest memory access.
enum { MemoryStreams = 16, WorkerSpans = MemoryStreams + 16 };
typedef struct {
    unsigned offset, committed;
} WorkerSpan;
static WorkerSpan worker_spans[WorkerSpans];
// Find an unused byte range at or beyond *base. Guest-visible bitmaps
// start on pages. Short-lived transfers use private gaps in this same
// pool, without allocating a guest handle or expanding the mapping.
static int pixel_range(unsigned *base, unsigned length) {
    if (!pixel_pool)
        return 0;
    unsigned offset = *base;
    for (;;) {
        if (length > pixel_capacity || offset > pixel_capacity - length)
            return 0;
        unsigned end = offset;
        for (unsigned i = 0; i < BitmapCount; i++) {
            const Surface *b = bitmaps + i;
            if (b->id && b->offset < offset + length && b->offset + b->committed > end)
                end = b->offset + b->committed;
        }
        for (unsigned i = 0; i < IconSlots; i++) {
            const PrivateIcon *icon = private_icons + i;
            if (icon->id && icon->offset < offset + length && icon->offset + icon->committed > end)
                end = icon->offset + icon->committed;
        }
        for (unsigned i = 0; i < WorkerSpans; i++) {
            const WorkerSpan *s = worker_spans + i;
            if (s->committed && s->offset < offset + length && s->offset + s->committed > end)
                end = s->offset + s->committed;
        }
        if (end == offset) {
            *base = offset;
            return 1;
        }
        offset = end;
    }
}
// First-fit over a fixed page budget. Host offsets and guest address
// slots are independent. A reused allocation is always cleared in full.
static Surface *allocate_bitmap(unsigned w, unsigned h, unsigned bits, int dib, int top_down) {
    if (!w || !h || w > 2048 || h > 2048 || (bits != 1 && bits != 24 && bits != 32))
        return 0;
    unsigned alignment = dib ? 32 : 16;
    unsigned row = ((w * bits + alignment - 1) / alignment) * (alignment / 8);
    if (h > PixelBytes / row)
        return 0;
    unsigned length = (row * h + Page - 1) & ~(Page - 1);
    unsigned offset = 0, slot = BitmapCount;
    for (unsigned i = 0; i < BitmapCount; i++)
        if (!bitmaps[i].id) {
            slot = i;
            break;
        }
    if (slot == BitmapCount)
        return 0;
    if (!pixel_range(&offset, length))
        return 0;
    memset(pixel_pool + offset, 0, length);
    Surface *b = bitmaps + slot;
    *b = (Surface){.id = gdi_id(ObjBitmap),
                   .width = w,
                   .height = h,
                   .bits = bits,
                   .dib = dib,
                   .row = row,
                   .top_down = top_down,
                   .offset = offset,
                   .committed = length};
    return b;
}
static u8 *bitmap_row(const Surface *b, unsigned y) {
    if (b->id == MonoPixel)
        return stock_bits[b - stock_bitmap];
    return pixel_pool + b->offset + (b->top_down ? y : b->height - 1 - y) * b->row;
}
// Raw pixels are BGR(X) bytes. COLORREF packs red in the low byte.
// The spare high byte must survive a same-format SRCCOPY.
static u32 reverse_rgb(u32 rgb) {
    return (rgb >> 16 & 255) | (rgb & 0xff00) | (rgb & 255) << 16;
}
static u32 raw_pixel(const Surface *b, unsigned x, unsigned y) {
    const u8 *p = bitmap_row(b, y);
    if (b->bits == 1)
        return p[x / 8] & (0x80u >> (x % 8)) ? 0xffffff : 0;
    return decode(p + x * (b->bits / 8), b->bits / 8);
}
static void put_raw(const Surface *b, unsigned x, unsigned y, u32 raw) {
    u8 *p = bitmap_row(b, y);
    if (b->bits == 1) {
        u8 mask = 0x80u >> (x % 8);
        if ((raw & 0xffffff) == 0xffffff)
            p[x / 8] |= mask;
        else
            p[x / 8] &= ~mask;
    } else
        encode(p + x * (b->bits / 8), b->bits / 8, raw);
}
