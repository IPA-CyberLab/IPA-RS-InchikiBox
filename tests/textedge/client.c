// Local limits of the IB16 text path, including a failed update at LONG_MAX.
#include "../textorigin/api.h"
API U GetLastError(void);
API U GetPixel(H, int, int);
API int SetPixelV(H, int, int, U);
API int GetBrushOrgEx(H, Point *);
API int SetBrushOrgEx(H, int, int, Point *);
enum { High = 0x7fffffff, Low = -High - 1 };
static int at(H dc, int x, int y) {
    struct {
        Point p;
        U canary;
    } result = {{0, 0}, 0x1abcdef};
    return GetCurrentPositionEx(dc, &result.p) && result.p.x == x && result.p.y == y &&
           result.canary == 0x1abcdef;
}
void start(void) {
    H dc = CreateCompatibleDC(0), peer = CreateCompatibleDC(dc);
    CHECK(dc && peer, 1);
    CHECK(GetPixel(dc, 0, 0) == 0 && GetPixel(dc, 0, 1) == ~0u, 2);
    CHECK(TextOutA(dc, 0, 0, " ", 1) && GetPixel(dc, 0, 0) == 0xffffff && GetPixel(peer, 0, 0) == 0,
          3);
    CHECK(SetPixelV(dc, 0, 0, 0) && !GetPixel(dc, 0, 0), 4);
    CHECK(!GetCurrentPositionEx(dc, 0) && GetLastError() == 87, 5);
    CHECK(SetBrushOrgEx(dc, 15, 99, 0) && MoveToEx(dc, 7, 13, 0), 6);
    Point p;
    CHECK(GetBrushOrgEx(dc, &p) && p.x == 15 && p.y == 99 && at(dc, 7, 13), 7);
    CHECK(SetTextAlign(dc, Update) == 0, 8);
    CHECK(SetTextAlign(dc, 4) == ~0u && GetLastError() == 87, 9);
    CHECK(SetTextAlign(dc, 16) == ~0u && GetTextAlign(dc) == Update, 10);
    CHECK(SetTextAlign(dc, 256) == ~0u && GetLastError() == 50 && GetTextAlign(dc) == Update, 11);
    CHECK(!TextOutA(dc, 0, 0, "\x93", 1) && GetLastError() == 1113 && at(dc, 7, 13), 12);
    CHECK(!TextOutW(dc, 0, 0, 0, 1) && at(dc, 7, 13), 13);
    CHECK(TextOutW(dc, 0, 0, L"A日本", 3) && at(dc, 47, 13), 14);
    CHECK(MoveToEx(dc, High - 7, 0, 0) && !TextOutW(dc, 0, 0, L"A", 1) && GetLastError() == 534 &&
              at(dc, High - 7, 0),
          15);
    CHECK(MoveToEx(dc, Low, Low, 0) && SetTextAlign(dc, Right | Bottom | Update) == Update, 16);
    CHECK(!TextOutW(dc, 0, 0, L"A", 1) && GetLastError() == 534 && at(dc, Low, Low), 17);
    CHECK(SetTextAlign(dc, Center | Baseline) == (Right | Bottom | Update), 18);
    CHECK(TextOutW(dc, Low, Low, L"A", 1) && !GetPixel(dc, 0, 0), 19);
    CHECK(SetTextAlign(dc, Update) == (Center | Baseline), 20);
    CHECK(MoveToEx(dc, 8, 3, 0) && TextOutW(dc, 0, 0, L"", 0) && at(dc, 8, 3), 21);
    CHECK(DeleteDC(dc) && DeleteDC(peer), 22);
    CHECK(GetTextAlign(dc) == ~0u && SetTextAlign(dc, 0) == ~0u && !MoveToEx(dc, 1, 2, 0), 23);
    ExitProcess(0);
}
