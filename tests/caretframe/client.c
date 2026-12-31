// This probe runs only inside a private two-window workspace.
#include "../caret/api.h"
#ifdef _M_ARM64
enum { X = 640 };
#else
enum { X = 48 };
#endif
void start(void) {
    H h = popup(X, 48);
    ShowWindow(h, 8);
    H dc = GetDC(h), brush = CreateSolidBrush(0x123456);
    Rect r = {0, 0, 80, 44};
    CHECK(dc && brush && FillRect(dc, &r, brush), 10);
    CHECK(DeleteObject(brush) && ReleaseDC(h, dc), 11);
    CHECK(GetCaretBlinkTime() == ~0u, 12);
    CHECK(CreateCaret(h, 0, 3, 8) && SetCaretPos(4, 6) && ShowCaret(h), 13);
    dc = GetDC(h);
    CHECK(dc && GetPixel(dc, 4, 6) == 0x123456 && ReleaseDC(h, dc), 14);
    CHECK(SetCaretPos(78, 42), 15);
    CHECK(HideCaret(h) && HideCaret(0), 16);
    ShowCaret(0);
    Info i = {.bytes = sizeof i};
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &i) && i.caret == h && !(i.flags & 1), 17);
    CHECK(ShowCaret(h), 18);
    CHECK(CreateCaret(h, (H)1, 6, 4) && SetCaretPos(-2, 1) && ShowCaret(h), 19);
    CHECK(DestroyCaret(), 20);
    CHECK(CreateCaret(h, 0, 0, 0) && SetCaretPos(10, 9) && ShowCaret(h), 21);
    // Unsupported shapes and overflowing coordinates must leave the old one intact.
    CHECK(!CreateCaret(h, (H)2, 3, 4) && !SetCaretPos(0x7fffffff, 0), 22);
    Point p;
    CHECK(GetCaretPos(&p) && p.x == 10 && p.y == 9, 23);
    CHECK(DestroyWindow(h) && !ShowCaret(0), 24);
    ExitProcess(0);
}
