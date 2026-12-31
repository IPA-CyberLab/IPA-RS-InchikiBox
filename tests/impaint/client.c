// Read our own EDIT's clipped DC. No host keyboard or screen access.
#include "../editor/windows.h"
typedef struct {
    int x, y;
} Point;
typedef struct {
    U style;
    Point point;
    Rect area;
} Form;
typedef struct {
    U index;
    Form f;
} Candidate;
API int ImmSetCompositionWindow(H, const Form *);
API int ImmSetCandidateWindow(H, const Candidate *);
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmNotifyIME(H, U, U, U);
API H SetFocus(H);
API int UpdateWindow(H);
API int PeekMessageW(Message *, H, U, U, U);
API int GetCaretPos(Point *);
#define CHECK(c, n)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static H edit, im;
static void flush(void) {
    Message m;
    while (PeekMessageW(&m, edit, 0x10d, 0x282, 1))
        DispatchMessageW(&m);
    CHECK(UpdateWindow(edit), 4);
}
static U color(int x, int y) {
    H dc = GetDC(edit);
    CHECK(dc, 5);
    U v = GetPixel(dc, x, y);
    CHECK(ReleaseDC(edit, dc), 6);
    return v;
}
static void show(Form f) {
    CHECK(ImmSetCompositionWindow(im, &f), 7);
    flush();
}
static void choose(Form f) {
    Candidate c = {0, f};
    CHECK(ImmSetCandidateWindow(im, &c), 8);
    flush();
}
static void exercise(H root, U mode) {
    edit = CreateWindowExW(0, L"EDIT", L"", 0x50000000 | mode, 0, 0, 246, 128, root, (H)1,
                           GetModuleHandleW(0), 0);
    CHECK(edit, 9);
    SetFocus(edit);
    im = ImmGetContext(edit);
    CHECK(im && ImmSetOpenStatus(im, 1), 10);
    show((Form){32, {10, 7}, {0}});
    CHECK(ImmSetCompositionStringW(im, 9, L"にほん", 6, 0, 0), 11);
    flush();
    Point p;
    CHECK(GetCaretPos(&p) && p.x == 58 && p.y == 7, 12);
    CHECK(color(11, 23) == 0x865415 && color(58, 10) == 0x802400, 13);
    show((Form){2, {20, 40}, {0}});
    CHECK(GetCaretPos(&p) && p.x == 68 && p.y == 40 && color(11, 23) == 0xffffff, 14);
    show((Form){1, {0}, {12, 20, 57, 40}});
    CHECK(color(13, 36) == 0x865415 && color(58, 36) == 0xffffff, 15);
    show((Form){32, {10, 7}, {0}});
    choose((Form){64, {91, 27}, {0}});
    CHECK(ImmNotifyIME(im, 0x15, 2, 0), 16);
    flush();
    CHECK(GetCaretPos(&p) && p.x == 42 && p.y == 7, 17);
    CHECK(color(91, 27) == 0x705f52 && color(93, 30) == 0x854313 && color(93, 48) == 0xffffff, 18);
    CHECK(ImmNotifyIME(im, 0x12, 0, 1), 19);
    flush();
    CHECK(color(93, 30) == 0xffffff && color(93, 48) == 0x854313, 20);
    choose((Form){128, {100, 44}, {70, 20, 180, 56}});
    CHECK(color(100, 44) == 0xffffff && color(100, 56) == 0x705f52, 21);
    choose((Form){128, {100, 97}, {70, 88, 180, 107}});
    CHECK(color(100, 97) == 0xffffff && color(100, 32) == 0x705f52, 22);
    CHECK(ImmNotifyIME(im, 0x11, 0, 0), 23);
    flush();
    CHECK(color(100, 32) == 0xffffff && color(11, 23) == 0x865415, 24);
    CHECK(ImmNotifyIME(im, 0x15, 1, 0), 25);
    flush();
    W result[5];
    CHECK(GetWindowTextW(edit, result, 5) == 3 && result[0] == 0x30cb && result[2] == 0x30f3, 26);
    CHECK(color(11, 23) == 0xffffff, 27);
    CHECK(ImmReleaseContext(edit, im) && DestroyWindow(edit), 28);
}
void start(void) {
    H instance = GetModuleHandleW(0);
    Class c = {0, DefWindowProcW, 0, 0, instance, 0, 0, 0, 0, L"IbImeDisplay"};
    CHECK(RegisterClassW(&c), 2);
#ifdef _M_ARM64
    int x = 350;
#else
    int x = 16;
#endif
    H root = CreateWindowExW(0, c.name, c.name, 0x80000000, x, 32, 256, 144, 0, 0, instance, 0);
    CHECK(root, 3);
    ShowWindow(root, 8);
    exercise(root, 128);
    exercise(root, 4);
    CHECK(DestroyWindow(root), 29);
    ExitProcess(0);
}
