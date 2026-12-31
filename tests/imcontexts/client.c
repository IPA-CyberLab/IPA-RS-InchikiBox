// Local contracts for this private IME. No global keyboard settings.
#include "../imlinks/api.h"
typedef struct {
    U style;
    Point point;
    Rect bounds;
} Form;
_Static_assert(sizeof(Form) == 28, "COMPOSITIONFORM layout");
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmNotifyIME(H, U, U, U);
API int ImmGetCompositionWindow(H, Form *);
API int ImmSetCompositionWindow(H, const Form *);
API int ImmSetConversionStatus(H, U, U);
API int ImmGetConversionStatus(H, U *, U *);
API int PeekMessageW(Message *, H, U, U, U);
API U GetLastError(void);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
static H root;
static void empty(void) {
    Message msg;
    CHECK(!PeekMessageW(&msg, 0, 0x10d, 0x282, 1), 6);
}
static void event(H w, U expected, U detail) {
    Message m;
    CHECK(PeekMessageW(&m, 0, 0x10d, 0x282, 1) && m.hwnd == w && m.msg == expected &&
              m.wp == detail,
          7);
}
static U worker(H other) {
    CHECK(!ImmDestroyContext(other) && GetLastError() == 6, 8);
    CHECK(!ImmAssociateContext(root, other) && GetLastError() == 1400, 9);
    CHECK(!ImmGetOpenStatus(other) && GetLastError() == 6, 10);
    H own = ImmCreateContext();
    CHECK(own && own != other && ImmSetOpenStatus(own, 1) && ImmGetOpenStatus(own), 11);
    CHECK(ImmDestroyContext(own), 12);
    return 77;
}
static void parallel(H ic) {
    H t = CreateThread(0, 0, worker, ic, 0, 0);
    U status = 0;
    CHECK(t && WaitForSingleObject(t, 2000) == 0 && GetExitCodeThread(t, &status) && status == 77 &&
              CloseHandle(t),
          13);
}
static void capacity(H w, H d) {
    H a[8];
    for (U i = 0; i < 8; i++) {
        a[i] = ImmCreateContext();
        CHECK(a[i] && a[i] != d, 14);
        for (U j = 0; j < i; j++)
            CHECK(a[i] != a[j], 15);
    }
    CHECK(!ImmCreateContext() && GetLastError() == 1816, 16);
    for (U i = 0; i < 8; i++)
        CHECK(ImmDestroyContext(a[i]), 17);
    H fresh = ImmCreateContext();
    CHECK(fresh && fresh != a[0] && !ImmGetOpenStatus(fresh), 18);
    CHECK(!ImmAssociateContext(w, a[0]) && GetLastError() == 6 && current(w) == d, 19);
    CHECK(!ImmDestroyContext(a[0]) && GetLastError() == 6 && ImmDestroyContext(fresh), 20);
    for (U i = 0; i < 256; i++)
        CHECK(ImmGetContext(w) == d, 21);
    CHECK(!ImmGetContext(w) && GetLastError() == 1816, 22);
    for (U i = 0; i < 256; i++)
        CHECK(ImmReleaseContext(w, d), 23);
    CHECK(!ImmReleaseContext(w, d) && GetLastError() == 6, 24);
}
static void contents(H w, H ic, const W *text) {
    W out[2] = {0, 55};
    CHECK(current(w) == ic && ImmGetCompositionStringW(ic, 8, out, sizeof out) == 2 &&
              out[0] == text[0] && out[1] == 55,
          25);
}
static void begin(H w, H ic, const W *text) {
    CHECK(ImmSetCompositionStringW(ic, 9, text, 2, 0, 0), 26);
    event(w, 0x10d, 0);
    event(w, 0x10f, 0);
}
static void cancel(H w, H ic) {
    CHECK(ImmNotifyIME(ic, 0x15, 4, 0), 27);
    event(w, 0x10f, 0);
    event(w, 0x10e, 0);
}
void start(void) {
    H x = ImmCreateContext(), y = ImmCreateContext();
    CHECK(x && y && x != y && ImmSetOpenStatus(x, 1) && ImmSetConversionStatus(x, 0x1b, 0), 28);
    Form p = {2, {12, 9}, {0}}, f;
    CHECK(ImmSetCompositionWindow(x, &p) && ImmGetCompositionWindow(x, &f) && f.style == 2 &&
              f.point.x == 12 && f.point.y == 9,
          29);
    CHECK(!ImmSetCompositionStringW(x, 9, L"無", 2, 0, 0) && GetLastError() == 1400, 30);
    root = popup(0, 0);
    H a = child(root, 1), b = child(root, 2), g = child(a, 3), d = current(root);
    CHECK(d && current(a) == d && current(b) == d && current(g) == d && d != x && d != y, 31);
    CHECK(!ImmDestroyContext(d) && GetLastError() == 6, 32);
    H borrow = ImmGetContext(a);
    CHECK(ImmAssociateContext(a, x) == d && ImmAssociateContext(b, x) == d, 33);
    CHECK(!ImmReleaseContext(b, borrow) && GetLastError() == 6 && ImmReleaseContext(a, borrow), 34);
    CHECK(ImmAssociateContext(g, y) == d && !ImmDestroyContext(x) && GetLastError() == 170, 35);
    CHECK(!ImmAssociateContextEx(root, 0, 2) && GetLastError() == 87 && current(a) == x, 36);
    U mode = 0;
    CHECK(ImmGetConversionStatus(x, &mode, 0) && mode == 0x1b && ImmGetOpenStatus(x), 37);
    CHECK(ImmGetConversionStatus(y, &mode, 0) && mode == 0x19 && !ImmGetOpenStatus(y) &&
              ImmGetCompositionWindow(y, &f) && !f.style,
          38);
    parallel(x);
    empty();
    CHECK(ImmSetOpenStatus(y, 1), 39);
    event(g, 0x282, 8);
    begin(a, x, L"字");
    begin(g, y, L"文");
    contents(b, x, L"字");
    contents(g, y, L"文");
    CHECK(!ImmAssociateContextEx(root, 0, Children) && GetLastError() == 170, 40);
    CHECK(current(root) == d && current(a) == x && current(g) == y && current(b) == x, 41);
    CHECK(ImmAssociateContext(b, 0) == x && !ImmGetContext(b), 42);
    cancel(a, x);
    contents(g, y, L"文");
    cancel(g, y);
    empty();
    CHECK(ImmGetContext(a) == x && ImmAssociateContext(a, d) == x, 43);
    CHECK(!ImmDestroyContext(x) && GetLastError() == 170, 44);
    CHECK(ImmReleaseContext(a, x) && ImmDestroyContext(x), 45);
    CHECK(!ImmSetOpenStatus(x, 1) && GetLastError() == 6, 46);
    CHECK(ImmAssociateContextEx(root, 0, Default | Children | SkipDetached) && !current(b) &&
              current(a) == d && current(g) == d,
          47);
    CHECK(!ImmAssociateContext(b, y) && current(b) == y && ImmGetContext(b) == y, 48);
    CHECK(DestroyWindow(b) && ImmDestroyContext(y), 49);
    capacity(a, d);
    CHECK(DestroyWindow(root), 50);
    ExitProcess(0);
}
