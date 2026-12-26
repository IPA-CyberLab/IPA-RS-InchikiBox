// Input is provided independently to both virtual desktops' tiles.
// No hooks, global keyboard state changes or host input injection.
#include "../editor/windows.h"
API int PeekMessageW(Message *, H, U, U, U);
API short GetKeyState(int);
API int GetKeyboardState(unsigned char *);

static Message m;
static H window;
static Class cls;
static unsigned sequence;

static void check(int valid) {
    if (!valid)
        ExitProcess(++sequence);
    sequence++;
}

static void consume(U message, U key, U detail) {
    check(GetMessageW(&m, 0, 0, 0) == 1);
    check(m.hwnd == window && m.msg == message && m.wp == key && (U)m.lp == detail);
}

static void keys(U mods, U key, int down) {
    unsigned char snapshot[256];
    check(GetKeyboardState(snapshot));
    check((GetKeyState(16) < 0) == !!(mods & 1) && (GetKeyState(17) < 0) == !!(mods & 2));
    check(snapshot[0xa0] == ((mods & 1) ? 128 : 0) && snapshot[0xa0] == snapshot[16] &&
          snapshot[0xa2] == ((mods & 2) ? 128 : 0) && snapshot[0xa2] == snapshot[17]);
    check((GetKeyState(key) < 0) == down && snapshot[key] == (down ? 128 : 0));
}

void start(void) {
    cls.proc = DefWindowProcW;
    cls.name = L"入力順";
    cls.instance = GetModuleHandleW(0);
    check(!!RegisterClassW(&cls));
    window =
        CreateWindowExW(0, cls.name, cls.name, 0x80000000, 0, 0, 160, 96, 0, 0, cls.instance, 0);
    check(!!window);
    check(PostMessageW(window, 0x100, 'N', 1));
    consume(0x100, 'N', 1);
    keys(0, 'N', 0);
    consume(0x100, 17, 0x1d0001);
    keys(2, 'C', 0);
    check(PeekMessageW(&m, 0, 0, 0, 0) && m.msg == 0x100 && m.wp == 16);
    keys(2, 'C', 0);
    consume(0x100, 16, 0x2a0001);
    keys(3, 'C', 0);
    consume(0x100, 'C', 0x2e0001);
    keys(3, 'C', 1);
    check(TranslateMessage(&m));
    consume(0x102, 3, 0x2e0001);
    consume(0x101, 'C', 0xc02e0001);
    keys(3, 'C', 0);
    consume(0x101, 16, 0xc02a0001);
    keys(2, 'C', 0);
    consume(0x101, 17, 0xc01d0001);
    keys(0, 'C', 0);
    consume(0x100, 16, 0x2a0001);
    consume(0x100, 'A', 0x1e0001);
    check(TranslateMessage(&m));
    consume(0x102, 'A', 0x1e0001);
    consume(0x101, 'A', 0xc01e0001);
    consume(0x101, 16, 0xc02a0001);
    consume(0x100, 37, 0x14b0001);
    keys(0, 37, 1);
    check(TranslateMessage(&m));
    consume(0x101, 37, 0xc14b0001);
    keys(0, 37, 0);
    for (int sign = 1; sign >= -1; sign -= 2) {
        check(GetMessageW(&m, 0, 0, 0) == 1 && m.msg == 0x20a && m.hwnd == window);
        check((U)m.wp == ((U)(sign * 120) << 16) && (m.x == 12 || m.x == 172) && m.y == 23);
        check((U)m.lp == (U)(m.x | (m.y << 16)));
    }
    ExitProcess(0);
}
