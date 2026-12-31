#include "../raster/api.h"
typedef Q (*Proc)(H, U, Q, Q);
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
    unsigned char reserved[32];
} Paint;
API H GetModuleHandleW(const W *);
API W RegisterClassW(const Class *);
API H CreateWindowExW(U, const W *, const W *, U, int, int, int, int, H, H, H, H);
API Q DefWindowProcW(H, U, Q, Q);
API int DestroyWindow(H);
API int ShowWindow(H, int);
API H GetDC(H);
API int ReleaseDC(H, H);
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API int InvalidateRect(H, const Rect *, int);
API int ValidateRect(H, const Rect *);
static Class wc;
API int StretchDIBits(H, int, int, int, int, int, int, int, int, const void *, const Header *, U,
                      U);
API int SetDIBitsToDevice(H, int, int, U, U, int, int, U, U, const void *, const Header *, U);
API int SetStretchBltMode(H, int);
static const Rect panel = {0, 0, 160, 96}, hole = {48, 32, 80, 64};
static volatile U phase, painted;
#ifdef _M_ARM64
enum { Red = 21 };
#else
enum { Red = 124 };
#endif
static void draw(H dc) {
    Header top = {.size = 40, .width = 7, .height = -5, .planes = 1, .bits = 24};
    Header bottom = {.size = 40, .width = 7, .height = 5, .planes = 1, .bits = 32};
    unsigned char pattern[120];
    U band[21];
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 7; ++x) {
            unsigned char *p = pattern + y * 24 + x * 3;
            p[0] = 3 + 22 * x;
            p[1] = 20 + 30 * y;
            p[2] = Red;
            if (y > 0 && y < 4)
                band[7 * (y - 1) + x] = 0x005af000 + 7 * y + x;
        }
        for (int x = 21; x < 24; ++x)
            pattern[y * 24 + x] = 250;
    }
    CHECK(SetStretchBltMode(dc, 3), 10);
    CHECK(StretchDIBits(dc, -8, -4, 168, 100, 0, 0, 7, 5, pattern, &top, 0, Copy) == 5, 11);
    CHECK(SetDIBitsToDevice(dc, 157, 89, 7, 5, 0, 0, 1, 3, band, &bottom, 0) == 3, 12);
    CHECK(!SetDIBitsToDevice(dc, 0, 0, 7, 5, 0, 0, 4, 3, band, &bottom, 0) && GetLastError() == 87,
          13);
    CHECK(!StretchDIBits(dc, 0, 0, 160, 96, 1, 0, 7, 5, pattern, &top, 0, Copy) &&
              GetLastError() == 87,
          14);
    CHECK(!StretchDIBits(dc, 0, 0, 160, 96, 0, 0, 7, 5, pattern, &top, 1, Copy) &&
              GetLastError() == 50,
          15);
}
static Q procedure(H w, U m, Q wp, Q lp) {
    if (m == 20)
        return 1;
    if (m != 15)
        return DefWindowProcW(w, m, wp, lp);
    Paint ps;
    H dc = BeginPaint(w, &ps);
    CHECK(dc, 20);
    if (phase) {
        draw(dc);
    } else {
        H brush = CreateSolidBrush(0x423018);
        CHECK(brush && FillRect(dc, &panel, brush) && DeleteObject(brush), 21);
    }
    CHECK(EndPaint(w, &ps), 22);
    painted++;
    return 0;
}
void start(void) {
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    wc.name = L"画像の拡大";
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    ShowWindow(w, 5);
    CHECK(UpdateWindow(w) && painted, 3);
    painted = 0;
    phase = 1;
    CHECK(InvalidateRect(w, 0, 0) && ValidateRect(w, &hole) && UpdateWindow(w) && painted == 1, 4);
    H dc = GetDC(w);
    CHECK(dc && GetPixel(dc, 0, 0) == (0x031400 | Red) &&
              GetPixel(dc, 159, 95) == (0x878c00 | Red) && GetPixel(dc, 158, 90) == 0x16f05a &&
              GetPixel(dc, 52, 50) == 0x423018,
          5);
    CHECK(ReleaseDC(w, dc) && DestroyWindow(w), 6);
    ExitProcess(0);
}
