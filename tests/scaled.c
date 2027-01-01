#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *why, u64 value) {
    say(why);
    hex(value);
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/nls.h"
#include "../src/virtual.h"
#include "../src/surface.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            fail("scaled test line", __LINE__);                                                    \
    } while (0)
static u8 pixels[PixelBytes];
static Framebuffer screen;
static struct {
    unsigned owner;
} window;
static unsigned packets, flushes;
static u64 rpc(Message *m) {
    if (m->op == RenderList) {
        CHECK(packets == 0);
        replay(0, m);
        flushes++;
    } else {
        CHECK(raster_packet(0, m));
        packets++;
    }
    return m->value;
}
#include "../src/drawbatch.h"
#include "../src/gdi.h"
static ContextDC view;
static ContextDC *from, *to;
// Two pages already hold the source and destination. The same bounded
// pool must fit the image, mask and a further guest-visible bitmap.
static void icon_budget(void) {
    pixel_capacity = 5 * Page;
    PrivateIcon *icon = allocate_icon(32, 32, 32);
    CHECK(icon && icon->offset == 2 * Page && icon->committed == 2 * Page);
    icon_store(icon, 1023, 1, 0x40102030);
    icon_store(icon, 0, 1, 0x80402010);
    icon_store(icon, 1, 0, 0x00ff00ff);
    icon_store(icon, 2, 1, 0xff123456);
    CHECK(icon_pixel(icon, 0, 1, 0x235688) == 0xffffff);
    CHECK(icon_pixel(icon, 0, 2, 0x235688) == 0x80402010);
    CHECK((icon_pixel(icon, 0, 3, 0x235688) & 0xffffff) == 0x313b4c);
    CHECK(icon_pixel(icon, 1, 3, 0xff235688) == 0xff235688);
    CHECK(icon_pixel(icon, 2, 3, 0xff235688) == 0xff123456);
    CHECK(icon_sample(icon, 0) == 0x80402010);
    icon_store(icon, 3, 0, 0x0180fe7f);
    CHECK(icon_pixel(icon, 3, 3, 0x73235688) == 0x74235687);
    CHECK(!allocate_icon(32, 32, 32));
    Surface *edge = allocate_bitmap(1, 1, 32, 1, 1);
    CHECK(edge && edge->offset == 4 * Page);
    CHECK(dib_range(dib_address(edge), Page, R) == pixel_pool + 4 * Page);
    unsigned cursor = 0;
    CHECK(!pixel_range(&cursor, 1));
    CHECK(icon_mask(icon, 1023) == 0xffffff && icon_sample(icon, 1023) == 0x40102030);
    u64 handle = icon->id;
    CHECK(graphics_api(ApiDestroyIcon, &handle));
    // A private stream can claim the freed pages. No DIB may reuse them
    // until release, and then the allocation must clear the whole area.
    worker_spans[MemoryStreams - 1] = (WorkerSpan){2 * Page, 2 * Page};
    memset(pixel_pool + 2 * Page, 0x6a, 2 * Page);
    cursor = 0;
    CHECK(!pixel_range(&cursor, 1) && !allocate_bitmap(1, 1, 32, 1, 1));
    CHECK(!allocate_icon(1, 1, 32) && !dib_range(dib_address(edge) + Page, 1, R));
    worker_spans[MemoryStreams - 1] = (WorkerSpan){0};
    Surface *reuse = allocate_bitmap(32, 33, 32, 1, 1);
    CHECK(reuse && reuse->offset == 2 * Page);
    const u8 *data = dib_range(dib_address(reuse), 2 * Page, R);
    CHECK(data);
    for (unsigned i = 0; i < 2 * Page; i++)
        CHECK(!data[i]);
    CHECK(remove_gdi(edge->id) && remove_gdi(reuse->id));
    pixel_capacity = PixelBytes;
    icon = allocate_icon(2, 1, 32);
    CHECK(icon);
    icon->mask_only = 1;
    icon_store(icon, 0, 0, 0x123456);
    icon_store(icon, 1, 1, 0x654321);
    handle = icon->id;
    u64 duplicate = graphics_api(ApiCopyIcon, &handle);
    PrivateIcon *copy = icon_by_id(duplicate);
    CHECK(copy && copy != icon && !copy->mask_only && !copy->alpha);
    CHECK(icon_pixel(icon, 1, 2, 0xfedcba) == 0xfedcba);
    CHECK(graphics_api(ApiDestroyIcon, &handle));
    CHECK(icon_pixel(copy, 0, 2, 0xfedcba) == 0 && icon_pixel(copy, 1, 2, 0xfedcba) == 0xffffff);
    CHECK(icon_pixel(copy, 0, 3, 0xfedcba) == 0 && icon_pixel(copy, 1, 3, 0xfedcba) == 0x012345);
    CHECK(graphics_api(ApiDestroyIcon, &duplicate));
}
// Borrow an input array with the entire private pixel budget already
// occupied. Guard bytes at the ends of the two 24-bit rows are not pixels.
static void packed_transfer(void) {
    unsigned saved = pixel_capacity;
    pixel_capacity = 2 * Page;
    u64 base = dib_address(from->bitmap);
    u8 *p = access_at(base + 80, 40, W);
    memset(p, 0, 40);
    encode(p, 4, 40);
    encode(p + 4, 4, 2);
    encode(p + 8, 4, 2);
    encode(p + 12, 2, 1);
    encode(p + 14, 2, 24);
    u8 sample[] = {11, 22, 33, 44, 55, 66, 255, 255, 77, 88, 99, 100, 101, 102, 255, 255};
    memcpy(access_at(base, sizeof sample, W), sample, sizeof sample);
    u64 args[13] = {to->id, 0, 0, 4, 4, 0, 0, 2, 2, base, base + 80, 0, 0xcc0020};
    CHECK(graphics_api(ApiStretchDIBits, args) == 2);
    for (unsigned y = 0; y < 4; ++y)
        for (unsigned x = 0; x < 4; ++x)
            CHECK(raw_pixel(to->bitmap, x, y) == decode(sample + (y < 2 ? 8 : 0) + x / 2 * 3, 3));
    args[9] = dib_address(to->bitmap);
    CHECK(!graphics_api(ApiStretchDIBits, args) && last_error == 87);
    args[9] = base;
    args[12] = 0x00660046;
    CHECK(!graphics_api(ApiStretchDIBits, args) && last_error == 50);
    args[12] = 0xcc0020;
    args[2] = 0x7fffffff;
    CHECK(!graphics_api(ApiStretchDIBits, args));
    CHECK(raw_pixel(to->bitmap, 3, 3) == 0x42372c);
    // A top-down direct copy starts at array row zero. A scaled
    // subrectangle instead measures ySrc from the bottom.
    encode(p + 8, 4, (u32)-2);
    u64 cut[13] = {to->id, 0, 0, 2, 1, 0, 0, 2, 1, base, base + 80, 0, 0xcc0020};
    CHECK(graphics_api(ApiStretchDIBits, cut) == 1);
    CHECK(raw_pixel(to->bitmap, 0, 0) == decode(sample, 3));
    cut[3] = 4;
    CHECK(graphics_api(ApiStretchDIBits, cut) == 2);
    CHECK(raw_pixel(to->bitmap, 0, 0) == decode(sample + 8, 3));
    // The upper scanline is outside the requested lower rectangle.
    cut[3] = 2;
    cut[7] = 1;
    CHECK(graphics_api(ApiSetDIBitsToDevice, cut) == 1);
    CHECK(raw_pixel(to->bitmap, 0, 0) == decode(sample + 8, 3));
    cut[7] = 0;
    CHECK(graphics_api(ApiSetDIBitsToDevice, cut) == 1);
    CHECK(raw_pixel(to->bitmap, 0, 0) == decode(sample, 3));
    pixel_capacity = saved;
}
static void screen_transfer(void) {
    init_dc(&view, 15, 9);
    view.width = 15;
    view.height = 9;
    view.visible = pack_region(2, 1, 14, 9);
    view.screen = 2;
    display_context[1] = &view;
    PaintArea *area = display_area(0, 1);
    area->visible = view.visible;
    area->painting = 1;
    area->w = view.width;
    area->h = view.height;
    area->x = -2;
    area->y = -1;
    change_region(&area->clip, 2, 1, 14, 9, 1);
    change_region(&area->clip, 5, 4, 9, 7, 0);
    view.clip = area->bounds = describe_region(&area->clip);
    CHECK(view.clip >> 48 == 3);
    for (unsigned y = 0; y < 2; y++)
        for (unsigned x = 0; x < 3; x++)
            put_raw(from->bitmap, x, y, 0xab457912u + x + 256 * y);
    CHECK(brush_area(&view, 2, 1, 12, 8, brush_by_id(WhiteBrush)) && pending_draw.a == 1);
    u64 a[11] = {view.id, 2, 1, 12, 8, from->id, 0, 0, 3, 2, 0xcc0020};
    CHECK(graphics_api(ApiStretchBlt, a));
    CHECK(packets == 1 && flushes == 1 && !pending_draw.a);
    for (unsigned y = 0; y < (unsigned)Height; y++) {
        for (unsigned x = 0; x < (unsigned)Width; x++) {
            u8 *p = pixel_at(frames->painted, x, y);
            u32 raw = ((u32)p[0] << 16) | (p[1] << 8) | p[2];
            CHECK(raw ==
                  (in_region(&area->clip, x + 2, y + 1) ? 0x457912 + x / 4 + 256 * (y / 4) : 0));
            CHECK(!decode(pixel_at(frames->painted, Width + x, y), 3));
        }
    }
    // Changing direction must validate the complete source against the
    // outer view. A hidden area cannot be used as a source rectangle.
    u64 b[11] = {to->id, 0, 0, 4, 4, view.id, 0, 0, 12, 8, 0xcc0020};
    CHECK(!graphics_api(ApiStretchBlt, b) && last_error == 87 && packets == 1);
    b[6] = 2;
    b[7] = 1;
    CHECK(graphics_api(ApiStretchBlt, b) && packets == 2);
    CHECK(raw_pixel(to->bitmap, 0, 0) == 0x457912 && raw_pixel(to->bitmap, 3, 3) == 0x457a14);
    CHECK(!raw_pixel(to->bitmap, 1, 1));
    running = 1;
    CHECK(!graphics_api(ApiStretchBlt, a) && last_error == 5);
    CHECK(!graphics_api(ApiStretchBlt, b) && last_error == 5 && packets == 2);
    running = 0;
    // A clipped source leaves part of the destination alone. These
    // transfers require readback even for a memory-to-screen SRCCOPY.
    a[6] = (u32)-1;
    u64 saved = decode(pixel_at(frames->painted, 0, 0), 3);
    CHECK(graphics_api(ApiStretchBlt, a) && packets == 4);
    CHECK(saved == decode(pixel_at(frames->painted, 0, 0), 3));
    CHECK(decode(pixel_at(frames->painted, 11, 0), 3) != 0);
    a[6] = 0;
    a[10] = 0x457912;
    CHECK(graphics_api(ApiTransparentBlt, a) && packets == 6);
    // Standard size must be applied before clipping. With origin -8
    // the second half of this two-pixel image starts at logical x=8.
    PrivateIcon *icon = allocate_icon(2, 1, 24);
    CHECK(icon);
    icon_store(icon, 0, 0, 0x1f6aa2);
    icon_store(icon, 1, 0, 0xa4521c);
    u64 draw[4] = {view.id, (u32)-8, 0, icon->id};
    CHECK(graphics_api(ApiDrawIcon, draw) && packets == 8);
    for (unsigned y = 0; y < 9; y++)
        for (unsigned x = 0; x < 13; x++) {
            const u8 *p = pixel_at(frames->painted, x, y);
            unsigned color = (p[0] << 16) | (p[1] << 8) | p[2];
            CHECK(color ==
                  (in_region(&area->clip, x + 2, y + 1) ? (x < 6 ? 0x1f6aa2u : 0xa4521cu) : 0));
            CHECK(!decode(pixel_at(frames->painted, Width + x, y), 3));
        }
    CHECK(graphics_api(ApiDestroyIcon, draw + 3));
    CHECK(!graphics_api(ApiDrawIcon, draw) && packets == 8 && last_error == 1414);
}
static void guards(void) {
    unsigned cursor = 0;
    RasterArea x, y;
    CHECK(!raster_area(&x, from, (RasterBox){-1, 0, 2, 2}, &cursor, SnapshotPixels) &&
          last_error == 87);
    CHECK(!raster_area(&x, to, (RasterBox){0, 0, 0x7fffffff, 2}, &cursor, SnapshotPixels) &&
          last_error == 87);
    CHECK(!raster_area(&x, &view, (RasterBox){0, 0, 1, 0}, &cursor, UsePixels) && last_error == 87);
    CHECK(!cursor && raster_area(&x, from, (RasterBox){0, 0, 3, 2}, &cursor, SnapshotPixels));
    CHECK(x.bits->offset >= 2 * Page && cursor == x.bits->offset + 24);
    CHECK(!dib_range(DIB_BASE + x.bits->offset, 1, R));
    CHECK(raster_area(&y, to, (RasterBox){0, 0, 4, 4}, &cursor, SnapshotPixels));
    CHECK(y.bits->offset >= x.bits->offset + 24 && cursor == y.bits->offset + 64);
    CHECK(read_color(&x, 0, 0) == 0xab457912u && read_color(&y, 0, 0) == 0x457912);
    cursor = PixelBytes - 1;
    CHECK(!raster_area(&x, from, (RasterBox){0, 0, 3, 2}, &cursor, SnapshotPixels) &&
          last_error == 8);
    u64 bad[11] = {from->id, 0, 0, 2, 2, from->id, 0, 0, 3, 2, 0x01ff0000};
    CHECK(!graphics_api(ApiAlphaBlend, bad) && last_error == 87);
    bad[3] = 0x80000000u;
    CHECK(!graphics_api(ApiStretchBlt, bad) && last_error == 87);
    bad[3] = 3;
    bad[1] = 0x7fffffff;
    bad[10] = 0xcc0020;
    CHECK(graphics_api(ApiStretchBlt, bad));
    bad[1] = 0;
    bad[3] = 1;
    bad[4] = 1;
    Allowance backup = instructions;
    instructions.left = 0;
    CHECK(!graphics_api(ApiStretchBlt, bad) && last_error == 8);
    instructions = backup;
    CHECK(raw_pixel(from->bitmap, 0, 0) == 0xab457912u);
    CHECK(!raster_cost(16ul * 1024 * 1024 + 1) && instructions.left == backup.left);
    Surface *reused = allocate_bitmap(4, 2, 32, 1, 0);
    CHECK(reused && reused->offset == 2 * Page && !load(dib_address(reused), 8));
}
static void meshes(void) {
    memset(stack, 0, 80); // Initialize the complete vertex and mesh inputs.
    u64 a[6] = {to->id, STACK, 3, STACK + 64, 2, 0};
    save(STACK + 8, 2, 0xf000);
    save(STACK + 16, 4, 4);
    save(STACK + 20, 4, 4);
    save(STACK + 26, 2, 0xa000);
    save(STACK + 68, 4, 1);
    save(STACK + 76, 4, 3);
    // A bad index in the last shape must leave the first one unpainted.
    CHECK(!graphics_api(ApiGdiGradientFill, a) && last_error == 87);
    CHECK(raw_pixel(to->bitmap, 0, 0) == 0x457912);
    a[4] = 257;
    CHECK(!graphics_api(ApiGradientFill, a) && last_error == 50);
    a[4] = 1;
    save(STACK + 16, 4, 32768);
    CHECK(!graphics_api(ApiGradientFill, a) && last_error == 87);
    save(STACK + 16, 4, 4);
    CHECK(graphics_api(ApiGradientFill, a));
    for (unsigned i = 0; i < 4; i++)
        CHECK(raw_pixel(to->bitmap, i, i) == 0xf00000 - 0x3c0000 * i + 0x2800 * i);
    // Alias both arrays with the destination, including mesh 2 over
    // the vertices that draw mesh 1.
    u64 p = dib_address(to->bitmap);
    for (unsigned i = 0; i < 32; i += 8)
        save(p + i, 8, load(STACK + i, 8));
    save(p + 32, 8, 1ul << 32);
    save(p + 40, 8, 1ul << 32);
    a[1] = p;
    a[2] = 2;
    a[3] = p + 32;
    a[4] = 2;
    CHECK(graphics_api(ApiGradientFill, a) && raw_pixel(to->bitmap, 2, 3) == 0x785000);
}
// Tiling must not reset source phase, lose the sharpen margin, or write
// outside the requested rectangle. Include the longest legal scan lines.
static void tiles(int sw, int sh, int w, int h) {
    Surface *s = allocate_bitmap(sw, sh, 24, 1, 1), *d = allocate_bitmap(w, h, 32, 1, 0);
    CHECK(s && d);
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++)
            put_raw(s, x, y, 0x35a94eu + 0x018349u * x - 0x3771u * y);
    RasterArea src = {.bits = s}, dst = {.bits = d};
    RasterBox box = {0, 0, w, h}, sample = {0, 0, sw, sh};
    static u32 expected[16384];
    CHECK(w * h <= 16384);
    for (int flags = 0; flags < 4; flags++) {
        Resample p = {{0, sw, w, flags & 1}, {0, sh, h, flags & 2}, sample, &src};
        render_half(&dst, box, 0, 0, &p);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                u32 pixel = read_color(&dst, x, y);
                CHECK(pixel <= 0xffffff);
                if (!flags)
                    expected[y * w + x] = pixel;
                else
                    CHECK(pixel ==
                          expected[(flags & 2 ? h - 1 - y : y) * w + (flags & 1 ? w - 1 - x : x)]);
                write_color(&dst, x, y, 0xa5123456u);
            }
        int vertical = w < h, n = vertical ? h : w;
        for (int i = 0; i < n;) {
            int next = i + n / 5 + 1;
            if (next > n)
                next = n;
            RasterBox tile = vertical ? (RasterBox){0, i, w, next} : (RasterBox){i, 0, next, h};
            render_half(&dst, tile, 0, 0, &p);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    u32 want =
                        expected[(flags & 2 ? h - 1 - y : y) * w + (flags & 1 ? w - 1 - x : x)];
                    CHECK(read_color(&dst, x, y) ==
                          ((vertical ? y : x) < next ? want : 0xa5123456u));
                }
            i = next;
        }
    }
    CHECK(remove_gdi(s->id) && remove_gdi(d->id));
}
static void support(void) {
    int weights[MaxTaps];
    // The sum of the side taps leaves a positive centre coefficient.
    // Evaluate the exact half point, small phase differences, and the
    // widest accepted kernel in both orientations.
    for (int taps = 1; taps <= MaxTaps; taps *= 2) {
        ScaleAxis axis = {0, 3, taps * 3 + 1, 0};
        CHECK(expansion_taps(axis) == taps);
        spread_weights(axis, taps, weights);
        long total = 0;
        for (int j = 0; j < taps; j++) {
            CHECK(weights[j] >= 0 && (!j || weights[j] <= weights[j - 1]));
            total += weights[j] * 2;
        }
        CHECK(total < SpreadOne);
    }
    ScaleAxis twice = {0, 2, 4, 0};
    spread_weights(twice, 1, weights);
    CHECK(weights[0] == SpreadOne / 4);
    // Resource refusal must precede drawing, also on the transposed path.
    u64 args[11] = {to->id, 0, 0, MaxTaps + 2, 1, from->id, 0, 0, 1, MaxTaps + 3, 0xcc0020};
    u32 saved = raw_pixel(to->bitmap, 0, 0);
    to->stretch = 4;
    for (int i = 0; i < 2; i++) {
        CHECK(!graphics_api(ApiStretchBlt, args) && last_error == 8 &&
              raw_pixel(to->bitmap, 0, 0) == saved);
        args[3] = 1;
        args[4] = MaxTaps + 2;
        args[8] = MaxTaps + 3;
        args[9] = 1;
    }
}
static void scale_bounds(void) {
    tiles(9, 8, 7, 5);
    tiles(4, 3, 5, 2);
    tiles(4, 6, 3, 7);
    tiles(3, 3, 11, 11);
    tiles(3, 12, 13, 2);
    tiles(12, 3, 2, 13);
    tiles(2047, 4, 2048, 2);
    tiles(4, 2047, 2, 2048);
    tiles(2048, 2, 2048, 1);
    tiles(5, 2048, 1, 2047);
    for (int len = 1; len <= 32767; len = len * 2 + 1)
        for (int extent = 1; extent <= 32767; extent = extent * 2 + 1) {
            ScaleAxis a = {0, len, extent, 0};
            int at[] = {0, extent / 2, extent - 1};
            for (unsigned i = 0; i < 3; i++) {
                Footprint f = footprint(a, at[i]);
                int total = 0;
                CHECK(f.first >= 0 && f.end <= len && f.first < f.end);
                for (int j = f.first; j < f.end; j++) {
                    int weight = covered(a, f, j);
                    CHECK(weight > 0 && weight <= Coverage);
                    total += weight;
                }
                CHECK(total == Coverage && point_sample(a, at[i]) >= 0 &&
                      point_sample(a, at[i]) < len);
            }
        }
}
#include "fontunit.h"
void boot(void) {
    pixel_pool = pixels;
    frames = &screen;
    setup_planes(Tiles);
    thread_memory = 1;
    from = dc_by_id(compatible_dc(0));
    to = dc_by_id(compatible_dc(0));
    Surface *a = allocate_bitmap(3, 2, 32, 1, 1), *b = allocate_bitmap(4, 4, 32, 1, 0);
    CHECK(from && to && a && b);
    font_objects();
    // The stock 1x1 bitmap and a selected 3x2 bitmap describe neither
    // the colour depth nor the resolution of their backing device.
    CHECK(dc_bitmap(from) == MonoPixel && display_caps(from, 12) == 32);
    CHECK(display_caps(from, 116) == 0 && display_caps(from, 14) == 1);
    CHECK(select_gdi(from, a->id) == MonoPixel && select_gdi(to, b->id) == MonoPixel);
    CHECK(display_caps(from, 8) == (u32)ScreenWidth && display_caps(from, 10) == (u32)ScreenHeight);
    CHECK(display_caps(from, 12) == 32 && display_caps(from, 88) == 96);
    to->stretch = 3;
    icon_budget();
    packed_transfer();
    screen_transfer();
    guards();
    meshes();
    support();
    scale_bounds();
    quit(0);
}
