// Report relative advances only. Metrics vary with the selected typeface.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U b) {
    if (pos)
        append(",");
    number(b);
}
static int point(H dc, int x, int y) {
    Point p;
    return GetCurrentPositionEx(dc, &p) && p.x == x && p.y == y;
}
static void draw(H dc, U mode, int wide) {
    Point size, p;
    field(SetTextAlign(dc, mode) == 0);
    field(GetTextAlign(dc) == mode);
    CHECK(MoveToEx(dc, 321, 119, 0), 7);
    int ok = wide ? GetTextExtentPoint32W(dc, L"Abc", 3, &size)
                  : GetTextExtentPoint32A(dc, "Abc", 3, &size);
    CHECK(ok && size.x > 0, 8);
    field(!!(wide ? TextOutW(dc, 13, 37, L"Abc", 3) : TextOutA(dc, 13, 37, "Abc", 3)));
    CHECK(GetCurrentPositionEx(dc, &p), 9);
    field(p.y == 119);
    field(p.x == 321);
    field(p.x == 321 + size.x);
    field(p.x == 321 - size.x);
    field(SetTextAlign(dc, 0) == mode);
}
void start(void) {
    H dc = CreateCompatibleDC(0), other = CreateCompatibleDC(0);
    CHECK(dc && other, 1);
    field(point(dc, 0, 0));
    field(GetTextAlign(dc) == 0);
    Point old;
    field(MoveToEx(dc, -54, 127, &old) && old.x == 0 && old.y == 0);
    field(point(dc, -54, 127));
    field(SetTextAlign(dc, Center | Bottom) == 0);
    int saved = SaveDC(dc);
    field(saved == 1);
    field(MoveToEx(dc, 37, -29, &old) && old.x == -54 && old.y == 127);
    field(SetTextAlign(dc, Right | Baseline | Update) == (Center | Bottom));
    field(point(other, 0, 0) && GetTextAlign(other) == 0);
    field(!!RestoreDC(dc, saved));
    field(point(dc, -54, 127));
    field(GetTextAlign(dc) == (Center | Bottom));
    field(SetTextAlign(dc, 0) == (Center | Bottom));
    for (U i = 0; i < 2; i++) {
        draw(dc, 0, i);
        draw(dc, Update, i);
        draw(dc, Right | Bottom, i);
        draw(dc, Right | Update, i);
        draw(dc, Center | Baseline | Update, i);
        draw(dc, Baseline | Update, i);
    }
    field(!!DeleteDC(dc));
    field(!!DeleteDC(other));
    finish(0);
}
