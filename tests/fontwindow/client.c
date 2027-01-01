// Draw the first four runs from fontpaint on a window. Distinct text
// colors let the desktop test check placement and DC ownership as well.
#include "../fontapi/api.h"
typedef Word (*Proc)(H, U, Word, Word);
typedef struct {
    U style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const W *menu, *name;
} Class;
typedef struct {
    int left, top, right, bottom;
} Rect;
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
API H CreateSolidBrush(U);
API int FillRect(H, const Rect *, H);
API U SetTextColor(H, U);
API U SetBkColor(H, U);
API int TextOutW(H, int, int, const W *, int);
API int TextOutA(H, int, int, const char *, int);
API int DrawTextW(H, const W *, int, Rect *, U);
API int DrawTextA(H, const char *, int, Rect *, U);
static const char narrow[] = "A\x93\xfa\x96\x7b";
static volatile U paints;
#ifdef _M_ARM64
enum { Ink = 0x6432e3 };
#else
enum { Ink = 0x643210 };
#endif
static Word proc(H w, U m, Word wp, Word lp) {
    if (m == 20)
        return 1;
    if (m != 15)
        return DefWindowProcW(w, m, wp, lp);
    Paint ps;
    H dc = BeginPaint(w, &ps);
    CHECK(dc, 4);
    Rect r = {0, 0, 160, 96};
    H fill = CreateSolidBrush(0);
    CHECK(fill && FillRect(dc, &r, fill) && DeleteObject(fill), 5);
    CHECK(SetTextColor(dc, Ink) == 0 && SetBkColor(dc, 0x12429a) == 0xffffff, 6);
    CHECK(TextOutW(dc, 1, 2, L"A日本", 3), 7);
    H regular = CreateFontW(-24, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    H original = SelectObject(dc, regular);
    CHECK(regular && original && TextOutA(dc, 3, 22, narrow, 5), 8);
    H bold = CreateFontW(32, 10, 0, 0, 700, 0, 1, 0, 128, 0, 0, 0, 0, L"IB16");
    CHECK(bold && SelectObject(dc, bold) == regular && DeleteObject(regular), 9);
    r = (Rect){-5, 48, 41, 73};
    CHECK(DrawTextW(dc, L"日本A", 3, &r, 0x20) == 32, 10);
    r = (Rect){55, 48, 117, 87};
    CHECK(DrawTextA(dc, narrow, 5, &r, 0x20) == 32, 11);
    CHECK(SelectObject(dc, original) == bold && DeleteObject(bold), 12);
    CHECK(EndPaint(w, &ps), 13);
    paints++;
    return 0;
}
void start(void) {
    Class wc = {0, proc, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"文字の大きさ"};
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    ShowWindow(w, 5);
    CHECK(UpdateWindow(w) && paints && DestroyWindow(w), 3);
    ExitProcess(0);
}
