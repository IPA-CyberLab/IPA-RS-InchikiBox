// A restored object must still honor a hole in the broker's paint clip.
#include "../dcsave/api.h"
typedef Word (*Proc)(H, U, Word, Word);
typedef struct {
    U style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const W *menu, *name;
} Class;
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    Byte reserved[32];
} Paint;
API H GetModuleHandleW(const W *);
API W RegisterClassW(const Class *);
API H CreateWindowExW(U, const W *, const W *, U, int, int, int, int, H, H, H, H);
API Word DefWindowProcW(H, U, Word, Word);
API int DestroyWindow(H);
API int ShowWindow(H, int);
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API int InvalidateRect(H, const Rect *, int);
API int ValidateRect(H, const Rect *);
API H GetDC(H);
API int ReleaseDC(H, H);
API int PtVisible(H, int, int);
#ifdef _M_ARM64
enum { Foreground = 0x982457 };
#else
enum { Foreground = 0x316ab1 };
#endif
enum { Paper = 0xdce6f3 };
static volatile U pass;
static Word proc(H w, U m, Word wp, Word lp) {
    if (m == 20)
        return 1;
    if (m != 15)
        return DefWindowProcW(w, m, wp, lp);
    Paint p;
    H dc = BeginPaint(w, &p);
    CHECK(dc && SaveDC(dc) == 1, 10);
    H brush = CreateSolidBrush(pass ? Foreground : Paper);
    H white = SelectObject(dc, brush);
    CHECK(brush && white && SaveDC(dc) == 2 && SelectObject(dc, white) == brush, 11);
    CHECK(!DeleteObject(brush) && RestoreDC(dc, -1), 12);
    if (pass) {
        Rect r;
        CHECK(GetClipBox(dc, &r) == 3 && !r.left && !r.top && r.right == 160 && r.bottom == 96, 13);
        CHECK(PtVisible(dc, 12, 19) && !PtVisible(dc, 57, 39) && PtVisible(dc, 100, 78), 14);
    }
    CHECK(PatBlt(dc, 0, 0, 160, 96, 0x00f00021) && RestoreDC(dc, 1), 15);
    CHECK(DeleteObject(brush), 16);
    // EndPaint must retire this stack as well as the visible selection.
    H lost = CreateSolidBrush(0x123456);
    CHECK(lost && SelectObject(dc, lost) == white && SaveDC(dc) == 1, 17);
    CHECK(EndPaint(w, &p) && DeleteObject(lost) && !RestoreDC(dc, 1), 18);
    pass++;
    return 0;
}
void start(void) {
    Class c = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"IbSavedView"};
    CHECK(RegisterClassW(&c), 1);
    H w = CreateWindowExW(0, c.name, c.name, 0x80000000, 0, 0, 160, 96, 0, 0, c.instance, 0);
    CHECK(w, 2);
    ShowWindow(w, 5);
    CHECK(UpdateWindow(w) && pass == 1, 3);
    static const Rect hole = {32, 29, 74, 58};
    CHECK(InvalidateRect(w, 0, 0) && ValidateRect(w, &hole) && UpdateWindow(w) && pass == 2, 4);
    H dc = GetDC(w);
    CHECK(dc && GetPixel(dc, 11, 11) == Foreground && GetPixel(dc, 34, 31) == Paper &&
              GetPixel(dc, 74, 58) == Foreground,
          5);
    CHECK(SaveDC(dc) == 1 && ReleaseDC(w, dc) && !RestoreDC(dc, -1), 6);
    H screen = GetDC(0);
    CHECK(screen && SaveDC(screen) == 1 && SetTextColor(screen, 32) == 0 && RestoreDC(screen, -1),
          7);
    CHECK(GetTextColor(screen) == 0 && !PatBlt(screen, 0, 0, 1, 1, 0x00f00021), 8);
    CHECK(ReleaseDC(0, screen) && DestroyWindow(w), 9);
    ExitProcess(0);
}
