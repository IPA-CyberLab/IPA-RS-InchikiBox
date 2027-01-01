// Render the reference lines with disjoint clips and custom advances.
#include "../textspace/api.h"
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
#ifdef _M_ARM64
enum { Ink = 0x6432e3 };
#else
enum { Ink = 0x643210 };
#endif
static volatile U paints;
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
    CHECK(SetBkMode(dc, 1), 6);
    // Reverse glyph order and split each negative advance across the
    // original two CP932 bytes. All text must survive deletion of the font.
    Area box = {1, 2, 41, 18};
    int back[] = {-6, -10, -3, -5, 8};
    CHECK(ExtTextOutA(dc, 25, 2, Clip | Opaque, &box,
                      "\x96\x7b\x93\xfa"
                      "A",
                      5, back),
          7);
    H large = CreateFontW(-24, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    H old = SelectObject(dc, large);
    CHECK(large && old, 8);
    // Fill before writing two clipped halves of the same run.
    box = (Area){3, 22, 63, 46};
    CHECK(ExtTextOutW(dc, 0, 0, Opaque, &box, 0, 0, 0), 9);
    box.right = 30;
    CHECK(ExtTextOutW(dc, 3, 22, Clip, &box, L"A日本", 3, 0), 10);
    box.left = 30;
    box.right = 63;
    int dx[] = {12, 3, 21, 20, 4};
    CHECK(ExtTextOutA(dc, 3, 22, Clip, &box, "A\x93\xfa\x96\x7b", 5, dx), 11);
    CHECK(SelectObject(dc, old) == large && DeleteObject(large), 12);
    CHECK(EndPaint(w, &ps), 17);
    paints++;
    return 0;
}
void start(void) {
    Class wc = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"文字の間隔"};
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    ShowWindow(w, 5);
    CHECK(UpdateWindow(w) && paints && DestroyWindow(w), 3);
    ExitProcess(0);
}
