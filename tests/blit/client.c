// Exercise a 24 bpp, upside-down DIB with three padding bytes per row.
// Read back only through the DC for this test's own popup.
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
static Header header = {40, 159, 91, 1, 24};
static const Rect pane = {0, 0, 160, 96}, hole = {45, 12, 58, 75}, mark = {3, 4, 30, 22};
static volatile U phase, painted;
#ifdef _M_ARM64
enum { Base = 0x332210, Face = 0x745431, Accent = 0x013cfb };
#else
enum { Base = 0x674d39, Face = 0x558811, Accent = 0x905b44 };
#endif
static void fill(H dc, const Rect *r, U color) {
    H brush = CreateSolidBrush(color);
    CHECK(brush && FillRect(dc, r, brush) && DeleteObject(brush), 10);
}
static void draw(H dc) {
    H memory = CreateCompatibleDC(dc);
    unsigned char *bits = 0;
    H bitmap = CreateDIBSection(dc, &header, 0, (void **)&bits, 0, 0);
    CHECK(memory && bitmap && bits, 11);
    H old = SelectObject(memory, bitmap);
    CHECK(old, 12);
    fill(memory, &pane, Face);
    fill(memory, &mark, Accent);
    CHECK(GdiFlush(), 13);
    bits[480 * 80 + 3 * 20] = 0x18;
    bits[480 * 80 + 3 * 20 + 1] = 0x9b;
    bits[480 * 80 + 3 * 20 + 2] = 0xde;
    CHECK(BitBlt(dc, -2, 2, 159, 91, memory, 0, 0, Copy), 14);
    CHECK(GetPixel(dc, 18, 12) == 0x189bde && GetPixel(dc, 48, 19) == ~0u, 15);
    CHECK(BitBlt(dc, 4, 7, 26, 16, dc, 1, 6, Copy), 16);
    CHECK(PatBlt(dc, 60, 7, 48, 31, Invert), 17);
    CHECK(SetPixel(dc, 12, 90, 0x00adfe) == 0x00adfe && SetPixelV(dc, 8, 0, 0x918209), 18);
    CHECK(GdiFlush() && SelectObject(memory, old) == bitmap && DeleteObject(bitmap) &&
              DeleteDC(memory),
          19);
}
static Q procedure(H w, U m, Q wp, Q lp) {
    if (m == 20)
        return 1;
    if (m != 15)
        return DefWindowProcW(w, m, wp, lp);
    Paint ps;
    H dc = BeginPaint(w, &ps);
    CHECK(dc, 20);
    if (phase)
        draw(dc);
    else
        fill(dc, &pane, Base);
    CHECK(EndPaint(w, &ps), 21);
    painted++;
    return 0;
}
void start(void) {
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    wc.name = L"画像の重なり";
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    ShowWindow(w, 5);
    CHECK(UpdateWindow(w) && painted, 3);
    phase = 1;
    painted = 0;
    CHECK(InvalidateRect(w, 0, 0) && ValidateRect(w, &hole) && UpdateWindow(w) && painted == 1, 4);
    H dc = GetDC(w);
    H memory = CreateCompatibleDC(dc);
    H bitmap = CreateCompatibleBitmap(dc, 160, 96);
    H old = SelectObject(memory, bitmap);
    CHECK(dc && memory && bitmap && old, 5);
    CHECK(BitBlt(memory, 0, 0, 160, 96, dc, 0, 0, Copy), 6);
    CHECK(GetPixel(memory, 48, 19) == Base && GetPixel(memory, 21, 13) == 0x189bde &&
              GetPixel(memory, 12, 90) == 0x00adfe && GetPixel(memory, 8, 0) == 0x918209 &&
              GetPixel(memory, 61, 9) == (Face ^ 0xffffff) && GetPixel(memory, 1, 2) == Face,
          7);
    CHECK(SelectObject(memory, old) == bitmap && DeleteObject(bitmap) && DeleteDC(memory), 8);
    CHECK(ReleaseDC(w, dc) && DestroyWindow(w), 9);
    ExitProcess(0);
}
