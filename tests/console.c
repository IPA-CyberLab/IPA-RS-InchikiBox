// Test inactive buffers without requiring a tty on the host.
#include "../src/linux.h"
#include "../src/bytes.h"
static _Noreturn void fail(const char *s, u64 n) {
    (void)s;

    quit(n);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/nls.h"
#include "../src/console.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            fail("screen line", __LINE__);                                                         \
    } while (0)
#define SCREEN(id, ...) console_api(Api##id, (const u64[13]){__VA_ARGS__})
static u64 make_screen(u32 access) {
    return SCREEN(CreateConsoleScreenBuffer, access, 3, 0, 1, 0);
}
static void lifetimes(void) {
    exe.subsystem = 2;
    CHECK(make_screen(ScreenRead) == ~0ul && last_error == 6);
    CHECK(!SCREEN(GetConsoleOutputCP, 0) && last_error == 6);
    exe.subsystem = 3;
    CHECK(SCREEN(GetConsoleOutputCP, 0) == 932);
    CHECK(!SCREEN(GetConsoleMode, 8, STACK) && last_error == 6);
    CHECK(!SCREEN(WriteConsoleW, 8, STACK, 1, STACK + 4, 0) && last_error == 1);
    CHECK(SCREEN(CreateConsoleScreenBuffer, ScreenRead, 0, 0, 2, 0) == ~0ul && last_error == 87);
    u64 h[ConsoleBuffers];
    for (unsigned i = 0; i < ConsoleBuffers; i++) {
        h[i] = make_screen(i ? ScreenRead : ScreenWrite);
        CHECK(h[i] != ~0ul);
    }
    CHECK(make_screen(ScreenRead) == ~0ul && last_error == 4);
    CHECK(!SCREEN(GetConsoleMode, h[0], STACK) && last_error == 5);
    CHECK(!SCREEN(WriteConsoleA, h[1], STACK, 1, STACK + 4, 0) && last_error == 5);
    CHECK(SCREEN(WriteConsoleA, h[0], STACK, 0, STACK + 4, 0) && !load(STACK + 4, 4));
    for (unsigned i = 0; i < ConsoleBuffers; i++) {
        CHECK(screen_close(h[i]));
        CHECK(!screen_close(h[i]) && last_error == 6);
    }
    u64 f = make_screen(ScreenWrite | ScreenRead);
    CHECK(!SCREEN(GetConsoleMode, h[0], STACK) && last_error == 6);
    CHECK(!SCREEN(SetConsoleMode, f, 4) && last_error == 50);
    CHECK(SCREEN(GetConsoleMode, f, STACK) && load(STACK, 4) == 3);
    CHECK(screen_close(f));
}
static void japanese(void) {
    u64 h = make_screen(ScreenRead | ScreenWrite), count = STACK + 64;
    save(STACK, 4, 0x7b96fa93);
    CHECK(SCREEN(WriteConsoleA, h, STACK, 4, count, 0) && load(count, 4) == 4);
    CHECK(SCREEN(GetConsoleScreenBufferInfo, h, STACK + 16) && load(STACK + 20, 4) == 4);
    CHECK(SCREEN(ReadConsoleOutputAttribute, h, STACK, 4, 0, count));
    CHECK(load(STACK, 8) == 0x0207010702070107ul);
    CHECK(SCREEN(SetConsoleCursorPosition, h, 1));
    save(STACK, 2, 'X');
    CHECK(SCREEN(WriteConsoleW, h, STACK, 1, count, 0) && load(count, 4) == 1);
    CHECK(SCREEN(ReadConsoleOutputCharacterW, h, STACK, 4, 0, count));
    CHECK(load(STACK, 4) == 0x00580020);
    CHECK(SCREEN(ReadConsoleOutputAttribute, h, STACK, 4, 0, count));
    CHECK(load(STACK, 4) == 0x00070007);
    CHECK(!SCREEN(SetConsoleCursorPosition, h, 0xffff) && last_error == 87);
    save(STACK, 4, 0xd8000041);
    CHECK(!SCREEN(WriteConsoleW, h, STACK, 2, count, 0) && last_error == 50);
    save(STACK, 1, 0x93);
    CHECK(!SCREEN(WriteConsoleA, h, STACK, 1, count, 0) && last_error == 1113);
    CHECK(SCREEN(GetConsoleScreenBufferInfo, h, STACK + 16) && load(STACK + 20, 4) == 2);
    CHECK(screen_close(h));
}
static void scroll(void) {
    u64 h = make_screen(ScreenRead | ScreenWrite), count = STACK + 64;
    unsigned bottom = (ConsoleRows - 1) << 16;
    CHECK(SCREEN(SetConsoleCursorPosition, h, bottom));
    for (unsigned i = 0; i < ConsoleRows * 3 + 2; i++) {
        save(STACK, 2, 'A' + (i % 26));
        save(STACK + 2, 2, '\n');
        CHECK(SCREEN(WriteConsoleW, h, STACK, 2, count, 0));
    }
    for (unsigned i = 0; i < ConsoleRows - 1; i++) {
        CHECK(SCREEN(ReadConsoleOutputCharacterW, h, STACK, 2, i << 16, count));
        CHECK(load(STACK, 2) == 'A' + ((ConsoleRows * 2 + 3 + i) % 26) &&
              load(STACK + 2, 2) == ' ');
    }
    CHECK(SCREEN(ReadConsoleOutputCharacterW, h, STACK, 99, bottom + ConsoleColumns - 1, count));
    CHECK(load(count, 4) == 1 && load(STACK, 2) == ' ');
    CHECK(screen_close(h));
}
static void clipping(void) {
    // A cell-by-cell oracle for each axis. Include reversed rectangles,
    // negative origins and clipping in the buffer and on the screen.
    for (int start = -6; start <= 8; ++start)
        for (int end = -6; end <= 8; ++end)
            for (int dst = -6; dst <= 8; ++dst) {
                int l = start, r = end, first = 5, last = -1;
                for (int x = 0; x < 5; ++x)
                    if (x >= start && x <= end && dst + x - start >= 0 && dst + x - start < 4) {
                        if (first == 5)
                            first = x;
                        last = x;
                    }
                int ok = screen_clip(&l, &r, 5, dst - start, 4);
                CHECK(ok == (last >= 0));
                CHECK(!ok || (l == first && r == last));
            }
}
static void areas(void) {
    u64 h = make_screen(ScreenRead | ScreenWrite), r = STACK + 128, count = STACK + 144;
    TextScreen *s = lookup_screen(h, 0);
    CHECK(s);
    // Force physical wrap between logical rows zero and one.
    s->origin = ConsoleCells - ConsoleColumns;
    for (unsigned i = 0; i < 12; i++)
        save(STACK + 4 * i, 4, 0x1c0041 + i);
    // (-1,-1)..(2,1) clips to (0,0)..(2,1) in a 4x3 source.
    save(r, 8, 0x00010002fffffffful);
    CHECK(SCREEN(WriteConsoleOutputW, h, STACK, 0x30004, 0, r));
    CHECK(load(r, 8) == 0x0001000200000000ul);
    CHECK(s->cells[s->origin].ch == 'F' && s->cells[s->origin + 2].ch == 'H');
    CHECK(s->cells[0].ch == 'J' && s->cells[2].ch == 'L');
    CHECK(s->cells[2].attr == 0x1c && s->cells[3].ch == ' ');
    memset(stack, 0x7d, 48);
    CHECK(SCREEN(ReadConsoleOutputW, h, STACK, 0x30004, 0x10001, r));
    CHECK(load(STACK, 4) == 0x7d7d7d7d && load(STACK + 20, 4) == 0x1c0046);
    CHECK(load(STACK + 32, 4) == 0x7d7d7d7d && load(STACK + 44, 4) == 0x1c004c);
    CHECK(!SCREEN(ReadConsoleOutputW, h, STACK, 0x18000, 0, r) && last_error == 87);
    // An empty transfer cannot touch the array or change the cursor.
    u64 old = load(STACK, 8);
    save(r, 8, 0x001a005100190050ul);
    CHECK(SCREEN(WriteConsoleOutputW, h, STACK, 0x20002, 0, r));
    CHECK(load(r, 8) == 0x001a005100190050ul);
    CHECK(!SCREEN(ReadConsoleOutputW, h, STACK, 0x20002, 0, r) && last_error == 87);
    CHECK(load(r, 8) == 0x0018004f00190050ul && load(STACK, 8) == old);
    save(r, 8, 0x0001000100000000ul);
    CHECK(!SCREEN(WriteConsoleOutputW, h, STACK, 0x20002, 2, r) && last_error == 87);
    CHECK(load(r, 8) == 0x0001000100000000ul);
    CHECK(!SCREEN(ReadConsoleOutputW, h, STACK, 0x20002, 2, r) && last_error == 1);
    CHECK(load(r, 8) == 0xffffffff00000000ul && load(STACK, 8) == old && !s->x && !s->y);
    CHECK(SCREEN(FillConsoleOutputAttribute, h, 0x4a, ~0u,
                 ((ConsoleRows - 1) << 16) + ConsoleColumns - 2, count));
    CHECK(load(count, 4) == 2);
    CHECK(screen_cell(s, ConsoleCells - 1)->attr == 0x4a && screen_cell(s, 0)->attr == 0x1c);
    save(STACK, 4, 0xd8000042);
    CHECK(!SCREEN(WriteConsoleOutputCharacterW, h, STACK, 2, 0, count) && last_error == 50);
    CHECK(screen_cell(s, 0)->ch == 'F');
    save(STACK, 2, 0x65e5);
    CHECK(SCREEN(WriteConsoleOutputCharacterW, h, STACK, 1, 0, count));
    CHECK(screen_cell(s, 0)->attr == 0x11c && screen_cell(s, 1)->attr == 0x21c);
    CHECK(SCREEN(FillConsoleOutputAttribute, h, 0x39, 1, 1, count));
    CHECK(screen_cell(s, 1)->attr == 0x239);
    CHECK(SCREEN(FillConsoleOutputCharacterW, h, 'Y', 1, 1, count));
    CHECK(screen_cell(s, 0)->attr == 0x1c && screen_cell(s, 0)->ch == ' ');
    CHECK(screen_cell(s, 1)->attr == 0x39 && screen_cell(s, 1)->ch == 'Y');
    CHECK(!SCREEN(WriteConsoleOutputCharacterW, h, STACK, 1, ConsoleColumns - 1, count));
    CHECK(last_error == 50 && !s->x && !s->y);
    CHECK(screen_close(h));
    u64 rd = make_screen(ScreenRead), wr = make_screen(ScreenWrite);
    CHECK(!SCREEN(WriteConsoleOutputW, rd, STACK, 0x10001, 0, r) && last_error == 5);
    CHECK(!SCREEN(ReadConsoleOutputW, wr, STACK, 0x10001, 0, r) && last_error == 5);
    CHECK(!SCREEN(SetConsoleCursorInfo, wr, STACK) && last_error == 5);
    save(STACK, 8, 19);
    CHECK(SCREEN(SetConsoleCursorInfo, rd, STACK));
    save(STACK, 8, 0x100000000ul);
    CHECK(!SCREEN(SetConsoleCursorInfo, rd, STACK) && last_error == 87);
    CHECK(SCREEN(GetConsoleCursorInfo, rd, STACK) && load(STACK, 8) == 19);
    CHECK(screen_close(rd) && screen_close(wr));
}
// Construct the oracle by clearing the selected source cells, then
// stamping the original characters onto their new destinations.
static void shifts(void) {
    u64 h = make_screen(ScreenRead), denied = make_screen(ScreenWrite);
    TextScreen *s = lookup_screen(h, 0);
    CHECK(s);
    u64 source = STACK, clip = source + 8, fill = clip + 8;
    save(source, 8, 0x0004000600010001ul); // x=1..6 y=1..4
    save(clip, 8, 0x0004000700000002ul);   // x=2..7 y=0..4
    save(fill, 4, 0x0034002e);
    CHECK(!SCREEN(ScrollConsoleScreenBufferW, denied, source, clip, 0, fill) && last_error == 5);
    CHECK(!SCREEN(ScrollConsoleScreenBufferW, h, source, 0, 0, 0) && last_error == 87);
    CHECK(screen_close(denied));
    s->origin = ConsoleCells - 2 * ConsoleColumns;
    for (int dy = -5; dy <= 5; ++dy) {
        for (int dx = -7; dx <= 7; ++dx) {
            ConsoleCell expected[6][9];
            for (int y = 0; y < 6; ++y) {
                for (int x = 0; x < 9; ++x) {
                    ConsoleCell c = {0x41 + x, 0x10 + y};
                    *screen_cell(s, y * ConsoleColumns + x) = c;
                    expected[y][x] =
                        y >= 1 && y <= 4 && x >= 2 && x <= 6 ? (ConsoleCell){'.', 0x34} : c;
                }
            }
            for (int y = 1; y <= 4; ++y)
                for (int x = 1; x <= 6; ++x)
                    if (x + dx >= 2 && x + dx <= 7 && y + dy >= 0 && y + dy <= 4)
                        expected[y + dy][x + dx] = (ConsoleCell){0x41 + x, 0x10 + y};
            u32 origin = ((u32)(dy + 1) << 16) | (u16)(dx + 1);
            CHECK(SCREEN(ScrollConsoleScreenBufferW, h, source, clip, origin, fill));
            for (int y = 0; y < 6; ++y)
                for (int x = 0; x < 9; ++x) {
                    ConsoleCell got = *screen_cell(s, y * ConsoleColumns + x);
                    CHECK(got.ch == expected[y][x].ch && got.attr == expected[y][x].attr);
                }
        }
    }
    CHECK(screen_close(h));
}
static void byte_pages(void) {
    u64 h = make_screen(ScreenRead | ScreenWrite), n = STACK + 28;
    CHECK(SCREEN(SetConsoleCP, UTF8) && SCREEN(GetConsoleCP, 0) == UTF8);
    CHECK(SCREEN(GetConsoleOutputCP, 0) == Japanese);
    CHECK(!SCREEN(SetConsoleCP, 0) && last_error == 87 && SCREEN(GetConsoleCP, 0) == UTF8);
    CHECK(SCREEN(SetConsoleCP, Japanese));
    CHECK(SCREEN(SetConsoleOutputCP, UTF8) && SCREEN(GetConsoleOutputCP, 0) == UTF8);
    CHECK(SCREEN(GetConsoleCP, 0) == Japanese);
    save(STACK, 4, 0xa597e641); // A日
    CHECK(SCREEN(WriteConsoleOutputCharacterA, h, STACK, 4, 0, n) && load(n, 4) == 4);
    save(STACK, 8, ~0ul);
    CHECK(SCREEN(ReadConsoleOutputCharacterA, h, STACK, 3, 0, n) && !load(n, 4));
    CHECK(load(STACK, 8) == 0xffffffffff000000ul);
    CHECK(SCREEN(ReadConsoleOutputCharacterW, h, STACK, 3, 0, n) && load(n, 4) == 2);
    CHECK(load(STACK, 8) == 0xffff000065e50041ul);
    CHECK(SCREEN(ReadConsoleOutputCharacterA, h, STACK, 4, 0, n) && !load(n, 4));
    CHECK(load(STACK, 8) == 0xffff000000000000ul);
    unsigned last = (ConsoleColumns - 3) | (ConsoleRows - 1) << 16;
    save(STACK, 4, 0xa597e641);
    CHECK(SCREEN(WriteConsoleOutputCharacterA, h, STACK, 4, last, n) && load(n, 4) == 4);
    save(STACK, 8, ~0ul);
    CHECK(SCREEN(ReadConsoleOutputCharacterA, h, STACK, 4, last, n) && load(n, 4) == 4);
    CHECK(load(STACK, 8) == 0xffffffffa597e641ul);
    save(STACK, 4, 0x0097e642);
    CHECK(!SCREEN(WriteConsoleOutputCharacterA, h, STACK, 3, 0, n) && last_error == 1113);
    CHECK(!SCREEN(WriteConsoleA, h, STACK, 3, n, 0) && last_error == 1113);
    CHECK(!SCREEN(FillConsoleOutputCharacterA, h, 0xe6, 2, 0, n) && last_error == 1113);
    save(STACK, 4, 0xa59796f0); // U+165E5 must not be truncated to a BMP character.
    CHECK(!SCREEN(WriteConsoleA, h, STACK, 4, n, 0) && last_error == 50);
    CHECK(!SCREEN(WriteConsoleOutputCharacterA, h, STACK, 4, 0, n) && last_error == 50);
    CHECK(SCREEN(SetConsoleOutputCP, Japanese));
    // Re-read the existing screen without rewriting it in the new page.
    save(STACK, 4, 0x7d7d7d7d);
    CHECK(SCREEN(ReadConsoleOutputCharacterA, h, STACK, 3, 0, n) && load(n, 4) == 3);
    CHECK(load(STACK, 4) == 0x7dfa9341);
    CHECK(SCREEN(FillConsoleOutputCharacterA, h, 0xb1, 2, 3, n) && load(n, 4) == 2);
    CHECK(SCREEN(ReadConsoleOutputCharacterA, h, STACK, 2, 3, n) && load(STACK, 2) == 0xb1b1);
    CHECK(screen_close(h));
    exe.subsystem = 2;
    CHECK(!SCREEN(SetConsoleOutputCP, UTF8) && last_error == 6);
    exe.subsystem = 3;
    CHECK(SCREEN(GetConsoleOutputCP, 0) == Japanese);
}
void boot(void) {
    lifetimes();
    japanese();
    scroll();
    clipping();
    areas();
    shifts();
    byte_pages();
    quit(0);
}
