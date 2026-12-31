// Only in a private runtime. Exercise the full printable range, the
// actual thread queue, and isolation of keyboard and caret snapshots.
#include "../keyconvert/api.h"
typedef struct {
    int x, y;
} Point;
API int CreateCaret(H, H, int, int);
API int SetCaretPos(int, int);
API int GetCaretPos(Point *);
API int DestroyCaret(void);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
static B state[256];
static H layout, hwnd;
static U owner;
static U observe(H ignored) {
    (void)ignored;
    Point point = {-1, -1};
    B other[256];
    CHECK(GetKeyboardLayout(owner) == layout && GetKeyboardLayout(0) == layout, 30);
    CHECK(GetKeyboardState(other) && !other[16] && !other[20], 31);
    CHECK(GetCaretPos(&point) && !point.x && !point.y, 32);
    CHECK(!SetCaretPos(10, 11) && GetLastError() == 5, 33);
    CHECK(!DestroyCaret() && GetLastError() == 5, 34);
    return 29;
}
API int GetKeyNameTextW(U, W *, int);
API int GetKeyNameTextA(U, char *, int);
static void check_legends(void) {
    W w[6] = {0, 0, 0, 0, 0, 0x9876};
    char a[6] = {0, 0, 0, 0, 0, '!'};
    for (U f = 1; f <= 24; f++) {
        U vk = 0x6f + f, scan = MapVirtualKeyExW(vk, 4, layout);
        CHECK(scan && MapVirtualKeyExW(scan, 3, layout) == vk, 40);
        if (f > 12) {
            CHECK(!GetKeyNameTextW(scan << 16, w, 5) && !GetKeyNameTextA(scan << 16, a, 5), 51);
            continue;
        }
        int n = f < 10 ? 2 : 3;
        CHECK(GetKeyNameTextW((scan << 16) | 2, w, 5) == n && !w[n], 41);
        CHECK(GetKeyNameTextA(scan << 16, a, 5) == n && !a[n], 42);
        CHECK(w[0] == 'F' && w[n - 1] == '0' + f % 10 && (n == 2 || w[1] == '0' + f / 10), 43);
        for (int i = 0; i < n; i++)
            CHECK(w[i] == (B)a[i], 44);
    }
    CHECK(w[5] == 0x9876 && a[5] == '!', 45);
    // Private-runtime contract, including zero capacity. The reference
    // probe uses positive sizes and records the visible result separately.
    for (U n = 0; n <= 11; n++) {
        W wide[12];
        char narrow[12];
        for (U i = 0; i < 12; i++)
            narrow[i] = wide[i] = 35;
        GetKeyNameTextW(0x0e0001, wide, n);
        GetKeyNameTextA(0x0e0001, narrow, n);
        for (U i = n; i < 12; i++)
            CHECK(wide[i] == 35 && narrow[i] == 35, 52);
    }
    // Unmapped names and invalid destinations leave the buffer intact.
    w[0] = 0x1234;
    CHECK(!GetKeyNameTextW(0xff0000, w, 5) && w[0] == 0x1234 && GetLastError() == 50, 46);
    CHECK(!GetKeyNameTextW(0x1e0000, w, -1) && w[0] == 0x1234 && GetLastError() == 87, 47);
    CHECK(!GetKeyNameTextA(0x1e0000, 0, 5) && GetLastError() == 87, 48);
}
static void compare(U ch, U key, U mods) {
    state[16] = state[0xa0] = (mods & 1) ? 128 : 0;
    state[17] = state[0xa2] = (mods & 2) ? 128 : 0;
    U scan = MapVirtualKeyExW(key, 4, layout);
    CHECK(scan && MapVirtualKeyExA(scan, 3, layout) == key, 4);
    W w[2] = {0, 0x1234};
    CHECK(ToUnicodeEx(key, scan, state, w, 1, 4, layout) == 1 && w[0] == ch && w[1] == 0x1234, 5);
    CHECK(SetKeyboardState(state), 6);
    Message msg = {hwnd, 0x100, key, 1 | (scan << 16), 0, 0, 0, 0};
    if (key != 32) {
        W name[3] = {0, 1, 0x7564};
        CHECK(GetKeyNameTextW(msg.lp, name, 2) == 1 && !name[1] && name[2] == 0x7564, 49);
        CHECK(name[0] == MapVirtualKeyExW(key, 2, layout), 50);
    }
    CHECK(TranslateMessage(&msg), 7);
    CHECK(PeekMessageW(&msg, hwnd, 0x102, 0x102, 1) && msg.msg == 0x102 && msg.wp == ch, 8);
    CHECK(!PeekMessageW(&msg, hwnd, 0x102, 0x102, 1), 9);
}
void start(void) {
    Class c = {0, DefWindowProcW, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"文字検査"};
    CHECK(RegisterClassW(&c), 1);
    hwnd = CreateWindowExW(0, c.name, c.name, 0x80000000, 12, 20, 80, 40, 0, 0, c.instance, 0);
    CHECK(hwnd, 2);
    owner = GetCurrentThreadId();
    layout = GetKeyboardLayout(owner);
    CHECK((W)(Word)layout == 0x411, 3);
    check_legends();
    U printed = 0, controlled = 0;
    for (U ch = 32; ch <= 126; ch++) {
        W packed = VkKeyScanW(ch);
        CHECK(packed != 65535 && packed == (W)VkKeyScanA((char)ch) && packed < 512, 10);
        compare(ch, packed & 255, packed >> 8);
        ++printed;
    }
    for (U key = 'A'; key <= 'Z'; key++) {
        compare(key - 'A' + 1, key, 2);
        ++controlled;
    }
    W w = 99;
    CHECK(!ToUnicodeEx(65, 30, state, &w, 1, 4, (H)3) && w == 99 && GetLastError() == 50, 11);
    CHECK(!ToUnicodeEx(65, 30, state, &w, 0, 4, layout) && w == 99 && GetLastError() == 87, 12);
    CHECK(!ToUnicodeEx(65, 30 | 0x8000, state, &w, 1, 4, layout) && !w, 13);
    CHECK(ToUnicodeEx(65, 30 | 0x8000, state, &w, 1, 6, layout) == 1 && w == 1, 14);
    W dest[9];
    for (U j = 0; j < 9; j++)
        dest[j] = 88;
    CHECK(ToUnicode(65, 30, state, dest, 8, 4) == 1 && dest[0] == 1 && dest[8] == 88, 35);
    for (U j = 1; j < 8; j++)
        CHECK(!dest[j], 36);
    CHECK(!ToUnicode(65, 30, state, dest, 65537, 4) && GetLastError() == 8 && dest[0] == 1, 37);
    H last = (H)1;
    CHECK(!GetKeyboardLayoutList(-1, &last) && last == (H)1 && GetLastError() == 87, 15);
    CHECK(!GetKeyboardLayoutNameW(0) && GetLastError() == 87, 16);
    CHECK((W)VkKeyScanExW('A', (H)3) == 65535 && GetLastError() == 50, 17);
    CHECK(CreateCaret(hwnd, 0, 2, 5) && SetCaretPos(24, -5), 18);
    state[16] = 128;
    state[20] = 1;
    CHECK(SetKeyboardState(state), 19);
    U id = 0, exit = 0;
    H t = CreateThread(0, 0, observe, 0, 0, &id);
    CHECK(t && id && id != owner && WaitForSingleObject(t, 4000) == 0 &&
              GetExitCodeThread(t, &exit) && exit == 29 && CloseHandle(t),
          20);
    Point p;
    CHECK(GetCaretPos(&p) && p.x == 24 && p.y == -5 && DestroyCaret(), 21);
    CHECK(GetKeyboardState(state) && state[16] == 128 && state[20] == 1, 22);
    CHECK(DestroyWindow(hwnd), 23);
    field(printed);
    field(controlled);
    field(exit);
    finish(0);
}
