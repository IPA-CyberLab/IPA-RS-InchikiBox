// Reconstruct the first two reference lines using a different placement
// mode per line. A later RestoreDC must leave queued text unchanged.
#include "../textorigin/api.h"
#include "../editor/windows.h"
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    Byte reserved[32];
} Paint;
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API U SetBkColor(H, U);
#ifdef _M_ARM64
enum { Ink = 0x6432e3 };
#else
enum { Ink = 0x643210 };
#endif
static volatile U paints;
static int at(H dc, int x, int y) {
    Point p;
    return GetCurrentPositionEx(dc, &p) && p.x == x && p.y == y;
}
static Word proc(H w, U m, Word wp, Word lp) {
    if (m == 20)
        return 1;
    if (m != 15)
        return DefWindowProcW(w, m, wp, lp);
    Paint ps;
    H dc = BeginPaint(w, &ps);
    Rect r = {0, 0, 160, 96};
    H fill = CreateSolidBrush(0);
    CHECK(dc && fill && FillRect(dc, &r, fill) && DeleteObject(fill), 4);
    CHECK(SetTextColor(dc, Ink) == 0 && SetBkColor(dc, 0x12429a) == 0xffffff, 5);
    CHECK(GetTextAlign(dc) == 0 && MoveToEx(dc, 1, 15, 0) &&
              SetTextAlign(dc, Baseline | Update) == 0,
          6);
    CHECK(TextOutW(dc, -500, -400, L"A", 1) && at(dc, 9, 15), 7);
    CHECK(TextOutA(dc, 300, 400, "\x93\xfa\x96\x7b", 4) && at(dc, 41, 15), 8);
    CHECK(SaveDC(dc) == 1, 9);
    H regular = CreateFontW(-24, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    CHECK(regular && SelectObject(dc, regular), 10);
    CHECK(SetTextAlign(dc, Right | Bottom) == (Baseline | Update), 11);
    CHECK(TextOutA(dc, 15, 46, "A", 1) && at(dc, 41, 15), 12);
    CHECK(SetTextAlign(dc, Center | Baseline) == (Right | Bottom), 13);
    CHECK(TextOutW(dc, 39, 42, L"日本", 2) && at(dc, 41, 15), 14);
    CHECK(MoveToEx(dc, -700, 19, 0) && RestoreDC(dc, -1) && DeleteObject(regular), 15);
    CHECK(GetTextAlign(dc) == (Update | Baseline) && at(dc, 41, 15), 16);
    CHECK(EndPaint(w, &ps), 17);
    paints++;
    return 0;
}
void start(void) {
    Class wc = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"文字の位置"};
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    ShowWindow(w, 5);
    CHECK(UpdateWindow(w) && paints && DestroyWindow(w), 3);
    ExitProcess(0);
}
