// Use only simple ASCII, solid backgrounds and relative advances.
// No system glyph pixels or names are saved.
#include "memory.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static void trace(H dc, int wide) {
    Area box = {4, 6, 15, 17};
    U color = wide ? 0x256436 : 0x31207e;
    CHECK(SetBkMode(dc, 1) && SetBkColor(dc, color) != ~0u, 2);
    field(!!(wide ? ExtTextOutW(dc, 0, 0, Opaque, &box, 0, 0, 0)
                  : ExtTextOutA(dc, 0, 0, Opaque, &box, 0, 0, 0)));
    field(GetPixel(dc, 4, 6) == color);
    field(GetPixel(dc, 14, 16) == color);
    field(GetPixel(dc, 15, 17) != color);
    field(GetPixel(dc, 3, 6) != color);
    field(SetTextAlign(dc, Update) == 0);
    static const int x[] = {13, 11, 10};
    static const int xy[] = {15, 8, 10, -5, 9, 1};
    Point p, extent;
    CHECK(GetTextExtentPoint32W(dc, L"ABC", 3, &extent) && extent.x > 0, 3);
    for (U i = 0; i < 4; i++) {
        CHECK(MoveToEx(dc, 24, 25, 0), 4);
        U mode = i == 2 ? Pair : i == 3 ? Clip : 0;
        const int *step = i == 0 ? 0 : i == 2 ? xy : x;
        const Area *limit = i == 3 ? &box : 0;
        int ok = wide ? ExtTextOutW(dc, 3, 4, mode, limit, L"ABC", 3, step)
                      : ExtTextOutA(dc, 3, 4, mode, limit, "ABC", 3, step);
        field(!!ok);
        CHECK(GetCurrentPositionEx(dc, &p), 5);
        field(p.x == 24 + (i == 0 ? extent.x : 34));
        field(p.y == 25);
        field(p.y == 21);
        field(p.y == 29);
    }
    field(SetTextAlign(dc, 0) == Update);
}
void start(void) {
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 1);
    void *pixels;
    H b = memory(dc, &pixels);
    H old = SelectObject(dc, b);
    CHECK(old, 6);
    trace(dc, 0);
    trace(dc, 1);
    CHECK(SelectObject(dc, old) == b && DeleteObject(b) && DeleteDC(dc), 7);
    finish(0);
}
