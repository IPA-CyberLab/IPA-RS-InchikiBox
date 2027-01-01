// Exercise a composition font on an EDIT, including a mid-composition
// resize, a masked field and the return to ordinary text after commit.
#include "../imfont/api.h"
typedef struct {
    U bytes, flags;
    H active, focus, capture, menu, move, caret;
    Rect rect;
} Info;
typedef struct {
    U style;
    Point point;
    Rect area;
} Form;
_Static_assert(sizeof(Info) == 72 && sizeof(Form) == 28, "input ABI");
API U GetCurrentThreadId(void);
API int GetGUIThreadInfo(U, Info *);
API int ImmSetCompositionWindow(H, const Form *);
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmNotifyIME(H, U, U, U);
API int UpdateWindow(H);
API int GetCaretPos(Point *);
API Word SendMessageW(H, U, Word, Word);
static H edit, im;
static void flush(void) {
    Message m;
    U n = 0;
    while (PeekMessageW(&m, edit, 0x10d, 0x282, 1)) {
        CHECK(++n <= 50, 4);
        DispatchMessageW(&m);
    }
    CHECK(UpdateWindow(edit), 5);
}
static U color(int x, int y) {
    H dc = GetDC(edit);
    CHECK(dc, 6);
    U v = GetPixel(dc, x, y);
    CHECK(ReleaseDC(edit, dc), 7);
    return v;
}
static Point caret(int height) {
    Info i;
    i.bytes = sizeof i;
    Point p;
    CHECK(GetCaretPos(&p) && GetGUIThreadInfo(GetCurrentThreadId(), &i), 8);
    CHECK(i.caret == edit && i.rect.x == p.x && i.rect.y == p.y, 9);
    CHECK(i.rect.right == p.x + 1 && i.rect.bottom == p.y + height, 10);
    return p;
}
static void show(Form f) {
    CHECK(ImmSetCompositionWindow(im, &f), 11);
    flush();
}
static void exercise(H root, U mode) {
    static const WideFont large = {{-24, 0, 0, 0, 700, 0, 0, 0, 128, 0, 0, 0, 0}, L"日本"};
    static const AnsiFont small = {{18, 9, 0, 0, 400, 0, 0, 1, 128, 0, 0, 0, 0}, "IB16"};
    edit = CreateWindowExW(0, L"EDIT", L"", 0x50000000 | mode, 0, 0, 246, 128, root, (H)1,
                           GetModuleHandleW(0), 0);
    CHECK(edit, 12);
    SetFocus(edit);
    if (mode == 32)
        SendMessageW(edit, 0xcc, '*', 0);
    im = ImmGetContext(edit);
    CHECK(im && ImmSetOpenStatus(im, 1), 13);
    show((Form){32, {10, 7}, {0}});
    CHECK(ImmSetCompositionFontW(im, &large), 14);
    CHECK(ImmSetCompositionStringW(im, 9, L"にほん", 6, 0, 0), 15);
    flush();
    Point p = caret(24);
    CHECK(p.x == (mode == 32 ? 46 : 82) && p.y == 7, 16);
    CHECK(color(11, 31) == 0x865415 && color(p.x, 30) == 0x802400, 17);
    CHECK(ImmSetCompositionFontA(im, &small), 18);
    flush();
    p = caret(18);
    CHECK(p.x == (mode == 32 ? 37 : 64) && p.y == 7, 19);
    CHECK(color(11, 31) == 0xffffff && color(11, 25) == 0x865415 && color(11, 16) == 0x865415, 20);
    show((Form){2, {182, 115}, {0}});
    p = caret(18);
    CHECK(p.x == (mode == 32 ? 209 : 236) && p.y == 110, 21);
    show((Form){1, {0}, {12, 20, 57, 40}});
    CHECK(color(13, 38) == 0x865415 && color(48, 38) == 0xffffff, 22);
    show((Form){0, {0}, {0}});
    caret(18);
    CHECK(ImmNotifyIME(im, 0x15, 1, 0), 23);
    flush();
    caret(16);
    W text[8];
    CHECK(GetWindowTextW(edit, text, 8) == 3 && text[0] == 0x306b && text[2] == 0x3093, 24);
    CHECK(ImmReleaseContext(edit, im) && DestroyWindow(edit), 25);
}
void start(void) {
    H instance = GetModuleHandleW(0);
    Class c = {0, DefWindowProcW, 0, 0, instance, 0, 0, 0, 0, L"IbFontEdit"};
    CHECK(RegisterClassW(&c), 1);
#ifdef _M_ARM64
    int x = 350;
#else
    int x = 16;
#endif
    H root = CreateWindowExW(0, c.name, c.name, 0x80000000, x, 32, 256, 144, 0, 0, instance, 0);
    CHECK(root, 2);
    ShowWindow(root, 8);
    exercise(root, 128);
    exercise(root, 4);
    exercise(root, 32);
    CHECK(DestroyWindow(root), 3);
    ExitProcess(0);
}
