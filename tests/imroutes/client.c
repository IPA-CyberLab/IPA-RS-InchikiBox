// The first EDIT uses hiragana. The second one starts disconnected and
// enables a separate katakana context after receiving one plain ASCII key.
#include "../editor/windows.h"
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API H ImmCreateContext(void);
API int ImmDestroyContext(H);
API H ImmAssociateContext(H, H);
API int ImmSetConversionStatus(H, U, U);
API U ImmGetVirtualKey(H);
API H SetFocus(H);
API H GetFocus(void);
static H field(H root, Word id, int y) {
    H h = CreateWindowExW(0, L"EDIT", L"", 0x50000080, 8, y, 144, 30, root, (H)id,
                          GetModuleHandleW(0), 0);
    CHECK(h, 4);
    return h;
}
static void content(H field, const W *s) {
    W text[16];
    U n = 0;
    while (s[n])
        n++;
    CHECK(GetWindowTextW(field, text, 16) == (int)n, 5);
    for (U i = 0; i <= n; i++)
        CHECK(text[i] == s[i], 6);
}
void start(void) {
    Class cls = {0, DefWindowProcW, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"InchikiRoute"};
    CHECK(RegisterClassW(&cls), 2);
    H root = CreateWindowExW(0, cls.name, L"", 0x80000000, 0, 0, 160, 96, 0, 0, cls.instance, 0);
    CHECK(root, 3);
    H a = field(root, 1, 10), b = field(root, 2, 52);
    H x = ImmCreateContext(), y = ImmCreateContext();
    CHECK(x && y && ImmSetOpenStatus(x, 1) && ImmSetOpenStatus(y, 1) &&
              ImmSetConversionStatus(y, 0x1b, 0),
          7);
    H d = ImmAssociateContext(a, x);
    CHECK(d && ImmAssociateContext(b, 0) == d && !ImmGetContext(b), 8);
    ShowWindow(root, 5);
    SetFocus(a);
    CHECK(GetFocus() == a, 9);
    U phase = 0, keys = 0;
    for (;;) {
        Message msg;
        CHECK(GetMessageW(&msg, 0, 0, 0) > 0, 10);
        if (msg.msg != 0x100) {
            DispatchMessageW(&msg);
            continue;
        }
        CHECK(msg.hwnd == GetFocus(), 11);
        if (msg.wp == 0xe5) {
            CHECK(ImmGetVirtualKey(msg.hwnd) != 0xe5 && TranslateMessage(&msg), 12);
            keys++;
        } else if (msg.wp == 'B') {
            CHECK(phase == 1 && msg.hwnd == b && !ImmGetContext(b) && TranslateMessage(&msg), 13);
        } else if (msg.wp == 0x71) {
            CHECK(phase++ == 0 && keys == 4, 14);
            content(a, L"か");
            CHECK(ImmGetCompositionStringW(x, 8, 0, 0) > 0, 15);
            SetFocus(b);
            CHECK(GetFocus() == b && ImmGetCompositionStringW(x, 8, 0, 0) == -1, 16);
        } else if (msg.wp == 0x72) {
            CHECK(phase++ == 1 && msg.hwnd == b, 17);
            content(b, L"b");
            CHECK(!ImmAssociateContext(b, y) && ImmGetContext(b) == y && ImmReleaseContext(b, y),
                  18);
        } else if (msg.wp == 0x73) {
            CHECK(phase++ == 2 && keys == 7, 19);
            content(a, L"か");
            content(b, L"bカ");
            SetFocus(a);
            CHECK(GetFocus() == a, 20);
        } else if (msg.wp == 0x74) {
            CHECK(phase == 3 && keys == 9, 21);
            content(a, L"かあ");
            content(b, L"bカ");
            CHECK(ImmAssociateContext(a, d) == x && ImmAssociateContext(b, d) == y, 22);
            CHECK(ImmDestroyContext(x) && ImmDestroyContext(y) && DestroyWindow(root), 23);
            ExitProcess(0);
        } else
            ExitProcess(24);
    }
}
