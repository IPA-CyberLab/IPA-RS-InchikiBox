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
void boot(void) {
    lifetimes();
    japanese();
    scroll();
    quit(0);
}
