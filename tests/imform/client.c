// The private IME reports only the modes and forms that it implements.
#include "../caret/api.h"
typedef struct {
    U style;
    Point p;
    Rect r;
} Form;
typedef struct {
    U index;
    Form f;
} Choice;
_Static_assert(sizeof(Form) == 28 && sizeof(Choice) == 32, "IMM32 ABI");
API H GetKeyboardLayout(U);
API int ImmIsIME(H);
API U ImmGetDescriptionW(H, W *, U);
API U ImmGetDescriptionA(H, char *, U);
API U ImmGetProperty(H, U);
API int ImmGetCompositionWindow(H, Form *);
API int ImmSetCompositionWindow(H, const Form *);
API int ImmGetCandidateWindow(H, U, Choice *);
API int ImmSetCandidateWindow(H, const Choice *);
API int PeekMessageW(Message *, H, U, U, U);
API U GetLastError(void);
static void identify(void) {
    H layout = GetKeyboardLayout(0);
    CHECK(layout && ImmIsIME(layout) && !ImmIsIME((H)1), 4);
    static const char name[] = "InchikiBox IME";
    U n = ImmGetDescriptionW(layout, 0, 0);
    CHECK(n == sizeof name - 1 && ImmGetDescriptionA(layout, 0, 0) == n, 5);
    W w[18];
    char a[18];
    w[n + 1] = a[n + 1] = 93;
    CHECK(ImmGetDescriptionW(layout, w, n + 1) == n && ImmGetDescriptionA(layout, a, n + 1) == n,
          6);
    for (U i = 0; i <= n; i++)
        CHECK(w[i] == (W)name[i] && a[i] == name[i], 7);
    CHECK(w[n + 1] == 93 && a[n + 1] == 93, 8);
    CHECK(ImmGetDescriptionA(layout, a, 4) == 3 && !a[3] && a[4] == name[4], 9);
    CHECK(!ImmGetDescriptionW(layout, w, 1) && !w[0] && w[1] == (W)name[1], 10);
    CHECK(!ImmGetDescriptionW((H)3, w, 3) && GetLastError() == 6 && !w[0], 11);
    CHECK(!ImmGetDescriptionA(layout, 0, 1) && GetLastError() == 87, 12);
    CHECK(ImmGetProperty(layout, 4) == 0x80000 && ImmGetProperty(layout, 8) == 0x1b, 13);
    CHECK(ImmGetProperty(layout, 20) == 1 && !ImmGetProperty(layout, 12) &&
              !ImmGetProperty(layout, 16) && !ImmGetProperty(layout, 24),
          14);
    CHECK(!ImmGetProperty(layout, 0) && GetLastError() == 50, 15);
}
static H h, im;
static void notice(U id) {
    Message m;
    if (id)
        CHECK(PeekMessageW(&m, h, 0x282, 0x282, 1) && m.wp == id && m.lp == (id == 9), 16);
    CHECK(!PeekMessageW(&m, h, 0x282, 0x282, 1), 17);
}
static void compare(Form a, Form b) {
    CHECK(a.style == b.style && a.p.x == b.p.x && a.p.y == b.p.y, 18);
    CHECK(a.r.x == b.r.x && a.r.y == b.r.y && a.r.right == b.r.right && a.r.bottom == b.r.bottom,
          19);
}
static void inspect(void) {
    Form out = {.style = 255};
    CHECK(ImmGetCompositionWindow(im, &out) && !out.style && !out.r.right, 20);
    Form point = {2, {-5, 2}, {7, 8, 13, 17}};
    CHECK(ImmSetCompositionWindow(im, &point) && ImmGetCompositionWindow(im, &out), 21);
    compare(point, out);
    notice(11);
    Form force = {32, {-15, -19}, {0}};
    CHECK(ImmSetCompositionWindow(im, &force) && ImmGetCompositionWindow(im, &out), 22);
    compare(force, out);
    notice(11);
    Form rect = {1, {0}, {5, 7, 90, 28}};
    CHECK(ImmSetCompositionWindow(im, &rect) && ImmGetCompositionWindow(im, &out), 23);
    compare(rect, out);
    notice(11);
    Form bad = rect;
    bad.r.y = 28;
    CHECK(!ImmSetCompositionWindow(im, &bad) && GetLastError() == 87, 24);
    bad.style = 64;
    CHECK(!ImmSetCompositionWindow(im, &bad) && GetLastError() == 50, 25);
    CHECK(!ImmGetCompositionWindow(im, 0) && GetLastError() == 87, 26);
    CHECK(ImmGetCompositionWindow(im, &out), 27);
    compare(rect, out);
    notice(0);
    Choice pos = {0, {64, {7, 23}, {0}}}, result = {.index = 3};
    CHECK(ImmSetCandidateWindow(im, &pos) && ImmGetCandidateWindow(im, 0, &result) && !result.index,
          28);
    compare(pos.f, result.f);
    notice(9);
    Choice exclude = {0, {128, {10, 12}, {-4, -1, 50, 21}}};
    CHECK(ImmSetCandidateWindow(im, &exclude) && ImmGetCandidateWindow(im, 0, &result), 29);
    compare(exclude.f, result.f);
    notice(9);
    result.index = 1;
    CHECK(!ImmSetCandidateWindow(im, &result) && GetLastError() == 50, 30);
    CHECK(!ImmGetCandidateWindow(im, 4, &result) && GetLastError() == 87 && result.index == 1, 31);
    CHECK(ImmGetCandidateWindow(im, 0, &result) && result.index == 0, 32);
    compare(exclude.f, result.f);
    notice(0);
    U n = 0;
    while (n < 4096 && PostMessageW(h, 0x8100, n, 0))
        n++;
    CHECK(n < 4096 && !ImmSetCandidateWindow(im, &pos) && GetLastError() == 1816, 33);
    CHECK(!ImmSetCompositionWindow(im, &point) && GetLastError() == 1816, 34);
    CHECK(ImmGetCandidateWindow(im, 0, &result) && ImmGetCompositionWindow(im, &out), 35);
    compare(exclude.f, result.f);
    compare(rect, out);
    for (U i = 0; i < n; i++) {
        Message m;
        CHECK(PeekMessageW(&m, h, 0x8100, 0x8100, 1) && m.wp == i, 36);
    }
    notice(0);
}
void start(void) {
    identify();
    h = popup(0, 0);
    im = ImmGetContext(h);
    CHECK(im, 37);
    inspect();
    CHECK(ImmReleaseContext(h, im), 38);
    Form out;
    CHECK(!ImmGetCompositionWindow(im, &out) && GetLastError() == 6, 39);
    CHECK(DestroyWindow(h), 40);
    ExitProcess(0);
}
