// The EDIT's current HFONT is the fallback only until the application
// sets a composition font. Committing restores the document metrics.
#include "../editfont/api.h"
typedef struct {
    U bytes, flags;
    H active, focus, capture, menu, move, caret;
    Rect rect;
} Info;
_Static_assert(sizeof(Info) == 72, "GUI thread layout");
API U GetCurrentThreadId(void);
API int GetGUIThreadInfo(U, Info *);
API int GetCaretPos(Point *);
API H SetFocus(H);
API int PeekMessageW(Message *, H, U, U, U);
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmSetCompositionFontW(H, const WideFont *);
API int ImmNotifyIME(H, U, U, U);
static void flush(H c) {
    Message m;
    U steps = 0;
    while (PeekMessageW(&m, c, 0x10d, 0x282, 1)) {
        CHECK(++steps <= 50, 4);
        DispatchMessageW(&m);
    }
    CHECK(UpdateWindow(c), 5);
}
static void caret(H c, int x, int h) {
    Info i = {.bytes = sizeof(Info)};
    Point p;
    CHECK(GetCaretPos(&p) && GetGUIThreadInfo(GetCurrentThreadId(), &i), 6);
    CHECK(i.caret == c && i.rect.x == p.x && i.rect.y == p.y, 7);
    CHECK(i.rect.bottom == h && i.rect.right == x + 1 && p.x == x && !p.y, 8);
}
static U pixel(H c, int x, int y) {
    H dc = GetDC(c);
    CHECK(dc, 9);
    U v = GetPixel(dc, x, y);
    CHECK(ReleaseDC(c, dc), 10);
    return v;
}
void start(void) {
    H p = root(DefWindowProcW), f = large_font();
#ifdef _M_ARM64
    U flags = Multi | AutoV;
    int divider = 1;
#else
    U flags = AutoH | 32;
    int divider = 2;
#endif
    H c = child(p, 1, L"EDIT", L"", Visible | flags, 0, 0, 156, 80);
    ShowWindow(p, 8);
    SetFocus(c);
    SendMessageW(c, SetFont, (Word)f, 0);
    CHECK(f && current(c) == f, 12);
    caret(c, 0, 24);
    H im = ImmGetContext(c);
    CHECK(im && ImmSetOpenStatus(im, 1), 13);
    CHECK(ImmSetCompositionStringW(im, 9, L"にほん", 6, 0, 0), 14);
    flush(c);
    caret(c, 72 / divider, 24);
    CHECK(pixel(c, 1, divider == 1 ? 23 : 24) == 0x865415, 15);
    static const WideFont small = {{-18, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0}, L"IB16"};
    CHECK(ImmSetCompositionFontW(im, &small), 16);
    flush(c);
    caret(c, 54 / divider, 18);
    CHECK(pixel(c, 1, 18) == 0x865415, 17);
    SendMessageW(c, SetFont, 0, 1);
    CHECK(!current(c), 18);
    caret(c, 54 / divider, 18);
    SendMessageW(c, SetFont, (Word)f, 1);
    CHECK(ImmNotifyIME(im, 0x15, 1, 0), 19);
    flush(c);
    caret(c, 72 / divider, 24);
    W out[8];
    CHECK(GetWindowTextW(c, out, 8) == 3 && out[0] == 0x306b && out[2] == 0x3093, 20);
    CHECK(ImmReleaseContext(c, im) && DestroyWindow(p) && DeleteObject(f), 21);
    ExitProcess(0);
}
