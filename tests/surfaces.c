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
#include "../src/virtual.h"
#include "../src/surface.h"
#include "../src/gdiobjects.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static u8 pixels[PixelBytes];
static void limits(void) {
    Surface *first = allocate_bitmap(512, 384, 32, 1, 1);
    Surface *second = allocate_bitmap(512, 384, 32, 1, 0);
    CHECK(first && second && first != second && !allocate_bitmap(512, 384, 32, 1, 1));
    CHECK(!allocate_bitmap(0, 1, 32, 1, 0) && !allocate_bitmap(2049, 1, 24, 1, 0));
    CHECK(!allocate_bitmap(1, 0x80000000u, 32, 1, 0));
    u64 id = first->id, addr = dib_address(first), end = addr + first->committed;
    CHECK(query_pages(addr, STACK, 48) == 48 && load(STACK + 40, 4) == PrivateState &&
          load(STACK + 24, 8) == first->committed && load(STACK + 36, 4) == 4);
    CHECK(!dib_range(addr - 1, 1, R) && !dib_range(addr, 1, X));
    CHECK(!dib_range(end, 1, R) && !dib_range(end - 1, 2, W) && !dib_range(addr, ~0ul, R));
    handler_count = 1;
    CHECK(!resolve_address(addr, 1, X, 1) && pending_trap == GuestAccess &&
          access_parameters[0] == 8);
    pending_trap = 0;
    save(addr, 4, 0x12345678);
    CHECK(raw_pixel(first, 0, 0) == 0x12345678 && !raw_pixel(second, 0, 0));
    save(dib_address(second), 4, 0xdeadbeef);
    CHECK(raw_pixel(second, 0, 383) == 0xdeadbeef);
    CHECK(remove_gdi(id) && !remove_gdi(id) && !surface_by_id(id));
    CHECK(query_pages(addr, STACK, 48) == 48 && load(STACK + 32, 4) == FreeState);
    CHECK(!resolve_address(addr, 1, R, 1) && pending_trap == GuestAccess &&
          access_parameters[0] == 0);
    pending_trap = 0;
    Surface *pad = allocate_bitmap(3, 2, 24, 1, 1);
    CHECK(pad && pad->row == 12 && dib_address(pad) == addr && pad->id != id && !load(addr, 8));
    put_raw(pad, 2, 0, 0x12345678);
    CHECK(load(addr + 6, 4) == 0x345678 && !load(addr + 12, 4));
    CHECK(remove_gdi(pad->id) && remove_gdi(second->id));
    Surface *mono = allocate_bitmap(17, 3, 1, 0, 0);
    CHECK(mono && !dib_address(mono) && !dib_range(DIB_BASE, 1, R) && mono->row == 4);
    put_raw(mono, 0, 1, 0xffffff);
    put_raw(mono, 16, 1, 0xffffff);
    CHECK(bitmap_row(mono, 1)[0] == 128 && bitmap_row(mono, 1)[2] == 128);
    CHECK(remove_gdi(mono->id));
    for (unsigned i = 0; i < BitmapCount; i++)
        CHECK(allocate_bitmap(1, 1, 32, 1, 0));
    CHECK(!allocate_bitmap(1, 1, 32, 1, 0));
    for (unsigned i = 0; i < BitmapCount; i++)
        CHECK(remove_gdi(bitmaps[i].id));
}
static void lifetime(void) {
    running = 1;
    thread_memory = 3;
    u64 one = compatible_dc(0), two = compatible_dc(one);
    CHECK(one && two && one != two);
    ContextDC *dc = dc_by_id(one);
    Surface *initial = dc->bitmap, *peer = dc_by_id(two)->bitmap;
    CHECK(initial && peer && initial != peer && initial->id == MonoPixel && peer->id == MonoPixel);
    CHECK(!dib_address(initial) && !raw_pixel(initial, 0, 0));
    put_raw(initial, 0, 0, 0xffffff);
    CHECK(raw_pixel(initial, 0, 0) == 0xffffff && !raw_pixel(peer, 0, 0));
    CHECK(save_state_dc(dc) == 1);
    u64 mono = compatible_bitmap(dc, 7, 11);
    CHECK(mono && select_gdi(dc, mono) == MonoPixel && !remove_gdi(mono));
    CHECK(restore_state_dc(dc, -1) && dc->bitmap == initial &&
          raw_pixel(initial, 0, 0) == 0xffffff);
    CHECK(select_gdi(dc, mono) == MonoPixel);
    CHECK(!select_gdi(dc_by_id(two), mono));
    Surface *other = allocate_bitmap(2, 2, 24, 0, 1);
    CHECK(other && !select_gdi(dc, other->id) && dc_bitmap(dc) == mono && remove_gdi(other->id));
    other = allocate_bitmap(2, 2, 24, 1, 1);
    CHECK(other && select_gdi(dc, other->id) == mono && select_gdi(dc, mono) == other->id);
    CHECK(remove_gdi(other->id));
    running = 0;
    thread_memory = 1;
    retire_contexts();
    CHECK(!dc_by_id(one) && dc_by_id(two) && remove_gdi(mono));
    u64 a = new_brush(0x723614), b = new_brush(0xaabbcc);
    CHECK(a && b && a != b);
    CHECK(select_gdi(dc_by_id(two), a) == WhiteBrush && !remove_gdi(a));
    CHECK(select_gdi(dc_by_id(two), WhiteBrush) == a && remove_gdi(b) && remove_gdi(a));
    CHECK(brush_by_id(WhiteBrush) && !brush_by_id(a));
    for (unsigned i = 1; i < MemoryDCs; i++)
        CHECK(compatible_dc(two));
    CHECK(!compatible_dc(two));
    CHECK(dc->bitmap == initial && !raw_pixel(initial, 0, 0));
}
static void truth_tables(void) {
    for (unsigned code = 0; code < 256; code++) {
        unsigned changes_s = 0, changes_p = 0;
        for (unsigned i = 0; i < 8; i++) {
            u32 p = i & 4 ? ~0u : 0, s = i & 2 ? ~0u : 0, d = i & 1 ? ~0u : 0;
            u32 value = code >> i & 1;
            CHECK(apply_rop(code, p, s, d) == (value ? ~0u : 0u));
            changes_s |= value ^ (code >> (i ^ 2) & 1);
            changes_p |= value ^ (code >> (i ^ 4) & 1);
        }
        CHECK(changes_s == !!needs_source(code) && changes_p == !!needs_pattern(code));
    }
}
void boot(void) {
    CHECK(!allocate_bitmap(8, 8, 32, 1, 0));
    CHECK(!dib_range(DIB_ADDRESS(0), 1, R));
    pixel_pool = pixels;
    pixel_capacity = 65536;
    unsigned cursor = pixel_capacity - 1;
    CHECK(pixel_range(&cursor, 1) && !pixel_range(&cursor, 2));
    CHECK(!allocate_bitmap(128, 129, 32, 1, 1));
    Surface *small = allocate_bitmap(128, 128, 32, 1, 1);
    CHECK(small && !allocate_bitmap(1, 1, 32, 1, 1));
    CHECK(dib_range(DIB_ADDRESS(0) + 65535, 1, W) == pixels + 65535);
    CHECK(!dib_range(DIB_ADDRESS(0) + 65536, 1, W));
    *small = (Surface){0};
    pixel_capacity = PixelBytes;
    limits();
    lifetime();
    truth_tables();
    quit(0);
}
