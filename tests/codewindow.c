// No PE bytes from external applications. Exercise both edges and the
// simultaneous omission of a later, unrelated zero range.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#include "../src/pagechannel.h"
static _Noreturn void fail(const char *why, u64 n) {
    unsigned length = 0;
    while (why[length])
        length++;
    call(Write, 2, why, length);
    (void)n;
    quit(254);
}
#include "../src/memory.h"
#define CHECK(c) do { if (!(c)) quit(__LINE__); } while (0)

static u8 dense[LargeExeLimit], packet[32771], prefix[WindowPrefix];
static void fixture(unsigned start) {
    memset(prefix, 0, sizeof prefix);
    encode(prefix, 2, 0x5a4d);
    encode(prefix + 60, 4, 128);
    u8 *h = prefix + 128;
    encode(h, 4, 0x4550);
    encode(h + 6, 2, 1);
    encode(h + 20, 2, 240);
    encode(h + 24, 2, 523);
    encode(h + 84, 4, 1024);
    u8 *s = h + 264;
    encode(s + 8, 4, WindowSize + 1024 * 1024);
    encode(s + 12, 4, 4096);
    encode(s + 16, 4, WindowSize + 1024 * 1024);
    encode(s + 20, 4, start);
    encode(s + 36, 4, 0x60000020);
}
static u8 tag(unsigned at) {
    return (at ^ (at >> 9) ^ (at >> 18) ^ (at >> 23)) & 255;
}
static u8 source[WindowSize + Page];
static void fill(unsigned page, u8 *dest) {
    Message m = {.op = ReadCodePage, .a = 1536, .b = page, .n = Page};
    send_code(&code_source, 1, &m);
    CHECK(!m.error && m.value && m.n == Page);
    memcpy(dest, m.data, Page);
}
static void deny(unsigned owner, unsigned bias, unsigned page, unsigned n) {
    Message m = {.op = ReadCodePage, .a = bias, .b = page, .n = n};
    send_code(&code_source, owner, &m);
    CHECK(m.error == 5 && !m.n && !m.value);
}
static void exercise(ZeroSection *z) {
    exe.va = 0x400000;
    exe.room = LargeExeLimit;
    z->used = dense_length(&exe);
    z->limit = LargeExeLimit;
    unsigned used = z->used;
    deny(1, 0, 0, Page);
    code_source = (PageSource){.data = source, .owner = 1};
    deny(0, 1536, 0, Page);
    deny(1, 1536, WindowSize / Page, Page);
    deny(1, 4096, 0, Page);
    deny(1, 1537, 0, Page);
    deny(1, 1536, 0, Page - 1);
    CHECK(!code_source.count);
    fill_code_page = fill;
    unsigned start = main_window.rva;
    u64 addr = exe.va + start;
    source[1536] = 11;
    source[1536 + Page - 1] = 22;
    source[1536 + Page] = 33;
    source[1536 + WindowSize - 1] = 44;
    dense[start - 1] = 55;
    dense[start] = 66;
    CHECK(!resolve_address(addr, 1, R, OptionalRead) && !code_source.count);
    handler_count = 1;
    CHECK(!cpu_access(addr, 1, W) && pending_trap && !code_source.count);
    pending_trap = 0;
    CHECK(*image_fetch(addr, 1) == 11 && *access_at(addr, 1, R) == 11);
    CHECK(*resolve_address(addr, 1, R, OptionalRead) == 11);
    CHECK(code_source.count == 1 && z->used == used + Page);
    deny(1, 1536, 0, Page);
    deny(1, 1024, 1, Page);
    CHECK(*image_fetch(addr + WindowSize - 1, 1) == 44);
    CHECK(*image_fetch(addr + Page, 1) == 33);
    CHECK(decode(cpu_access(addr + Page - 1, 2, X), 2) == (33 * 256 + 22));
    CHECK(decode(cpu_access(addr - 1, 2, R), 2) == (11 * 256 + 55));
    CHECK(decode(cpu_access(addr + WindowSize - 1, 2, R), 2) == (66 * 256 + 44));
    CHECK(code_source.count == 3 && z->used == used + 3 * Page);
    u8 *p = access_at(addr + 2 * Page, Page * 2, R);
    CHECK(!p[0] && !p[2 * Page - 1] && code_source.count == 5);
    CHECK(!resolve_address(addr + Page - 1, 2, R, OptionalRead));
}
void boot(void) {
    unsigned bytes = PagedExeLimit;
    u8 *s = prefix + 128 + 264;
    CodeWindow w = {0};
    fixture(1536);
    CHECK(!choose_window(&w, prefix, LargeExeLimit));
    CHECK(!choose_window(&w, prefix, bytes + 1));
    CHECK(!store_window(&w, dense, bytes, WindowPrefix, packet, 1));
    CHECK(!store_window(&w, dense, bytes, 0, packet, 0));
    CHECK(!store_window(&w, dense, bytes, bytes - 1, packet, 2));
    CHECK(!store_window(&w, dense, bytes, ~0u, packet, 1));
    encode(s + 36, 4, 0xe0000020);
    CHECK(!choose_window(&w, prefix, bytes));
    fixture(768);
    CHECK(!choose_window(&w, prefix, bytes));
    fixture(1024);
    encode(s + 8, 4, WindowSize);
    CHECK(!choose_window(&w, prefix, bytes));
    fixture(1024);
    encode(s + 16, 4, WindowSize + WindowBase);
    CHECK(!choose_window(&w, prefix, bytes));
    fixture(1024);
    encode(s + 12, 4, 0xfffff000);
    CHECK(!choose_window(&w, prefix, bytes));
    fixture(1024);
    encode(prefix + 60, 4, WindowPrefix - 128);
    CHECK(!choose_window(&w, prefix, bytes));
    fixture(4096);
    CHECK(choose_window(&w, prefix, bytes) && w.raw == WindowBase && w.rva == WindowBase);
    w = (CodeWindow){0};
    fixture(1536);
    for (unsigned at = 0; at < bytes;) {
        unsigned n = bytes - at;
        if (n > sizeof packet)
            n = sizeof packet;
        for (unsigned i = 0; i < n; i++)
            packet[i] = at + i < WindowPrefix ? prefix[at + i] : tag(at + i);
        CHECK(store_window(&w, dense, bytes, at, packet, n));
        at += n;
    }
    CHECK(w.raw == WindowBase + 1536 && w.rva == WindowBase + Page);
    for (unsigned i = WindowPrefix; i < bytes - WindowSize; i++)
        CHECK(dense[i] == tag(i < w.raw ? i : i + WindowSize));
    CHECK(!dense[bytes - WindowSize]);
    main_window = w;
    unsigned cut = 12 * 1024 * 1024;
    ZeroSection z = {.first = cut, .end = cut + 2 * ZeroBlock};
    exe.bytes = dense;
    exe.zero = &z;
    exe.extent = cut + 2 * ZeroBlock + Page;
    CHECK(window_size(&exe) == WindowSize && !window_size(&libraries[0]));
    CHECK(dense_length(&exe) == cut + Page - WindowSize);
    set_image_mode(&exe, w.rva / Page - 1, R);
    set_image_mode(&exe, w.rva / Page, R | W);
    set_image_mode(&exe, (cut - WindowSize) / Page, R);
    CHECK(image_mode(&exe, w.rva / Page - 1) == R);
    CHECK(image_mode(&exe, w.rva / Page) == (R | X));
    CHECK(image_mode(&exe, (w.rva + WindowSize) / Page - 1) == (R | X));
    CHECK(image_mode(&exe, (w.rva + WindowSize) / Page) == (R | W));
    CHECK(image_mode(&exe, cut / Page) == (R | W));
    CHECK(image_mode(&exe, z.end / Page) == R);
    CHECK(!image_mode(&exe, exe.extent / Page));
    CHECK(image_table(&exe, w.rva - 1, 1) == dense + w.rva - 1);
    CHECK(image_table(&exe, w.rva + WindowSize, Page) == dense + w.rva);
    CHECK(image_table(&exe, z.end, Page) == dense + cut - WindowSize);
    executable_span(&exe, w.rva, WindowSize);
    exercise(&z);
    quit(0);
}
