// Measure item height relative to the realized font, not to the machine's DPI.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static int row(H c, int combo) {
    return read_item(c, combo ? CbHeight : LbHeight, 0);
}
static int drop(H c) {
    Rect r;
    CHECK(SendMessageW(c, CbDropRect, 0, (Word)&r), 17);
    return r.bottom - r.y;
}
static void inspect(H p, H f, int height, int which) {
    int combo = which == 2;
    H c = child(p, 7, combo ? L"COMBOBOX" : L"LISTBOX", L"",
                combo   ? 3
                : which ? FreeHeight
                        : 0,
                2, 3, 96, 83);
    for (int i = 0; i < 5; i++)
        CHECK((int)SendMessageW(c, combo ? CbAdd : LbAdd, 0, (Word)L"A") == i, 3);
    CHECK(read_item(c, combo ? CbSet : LbSet, 1) == 1, 4);
    int before = row(c, combo), box = area_height(c);
    int field0 = combo ? read_item(c, CbHeight, -1) : 0;
    int full = combo ? drop(c) : 0;
    SendMessageW(c, SetFont, (Word)f, 0);
    field(current(c) == f);
    field(read_item(c, combo ? CbCur : LbCur, 0) == 1);
    field(row(c, combo) == height);
    field(area_height(c) == box);
    field(area_height(c) % height == 0);
    if (combo) {
        int text = read_item(c, CbHeight, -1);
        field(text == height + 2);
        field(area_height(c) == text + 6);
        field(drop(c) == full);
        field(drop(c) - area_height(c) == full - box);
    } else {
        Rect r;
        int ok = (int)SendMessageW(c, LbRect, 1, (Word)&r) != -1;
        field(ok);
        field(ok && r.bottom - r.y == height);
        field(ok && r.y == height);
        field(read_item(c, LbTop, 0) == 0);
    }
    field(!SendMessageW(c, combo ? CbSetHeight : LbSetHeight, 0, 11));
    field(row(c, combo) == 11);
    SendMessageW(c, SetFont, (Word)f, 0);
    field(row(c, combo) == height);
    SendMessageA(c, SetFont, 0, 0);
    field(!current(c));
    field(row(c, combo) == before);
    field(!combo || read_item(c, CbHeight, -1) == field0);
    field(read_item(c, combo ? CbCur : LbCur, 0) == 1);
    CHECK(DestroyWindow(c), 5);
}
void start(void) {
    H p = root(DefWindowProcW), f = large_font(), dc = CreateCompatibleDC(0);
    H old = SelectObject(dc, f);
    U tm[15];
    CHECK(f && old && GetTextMetricsW(dc, tm) && tm[0] && tm[0] < 100, 6);
    int height = tm[0];
    CHECK(SelectObject(dc, old) == f && DeleteDC(dc), 7);
    for (U i = 0; i < 3; i++)
        inspect(p, f, height, i);
    CHECK(DeleteObject(f) && DestroyWindow(p), 8);
    finish(0);
}
