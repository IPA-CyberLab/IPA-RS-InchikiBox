// Exercise row clipping and scrolling across a font switch in a hidden parent.
#include "../rowfont/api.h"
API U GetLastError(void);
static int point(H c, int y) {
    return (int)SendMessageW(c, LbPoint, 0, 4 + ((Word)y << 16));
}
static void bounds(H c, int item, int top, int height) {
    Rect r;
    CHECK(SendMessageW(c, LbRect, item, (Word)&r) == 1 && r.x == 0 && r.right == 120 &&
              r.y == top && r.bottom == top + height,
          9);
    CHECK(point(c, top) == item && point(c, top + height - 1) == item, 10);
}
void start(void) {
    H p = root(DefWindowProcW), f = large_font();
    H a = child(p, 1, L"LISTBOX", L"", 0, 0, 0, 120, 80);
    H b = child(p, 2, L"LISTBOX", L"", FreeHeight, 0, 0, 120, 80);
    H c = child(p, 3, L"COMBOBOX", L"", 3, 0, 0, 120, 75);
    CHECK(f && area_height(a) == 80 && area_height(c) == 24, 3);
    for (int i = 0; i < 10; i++)
        CHECK((int)SendMessageW(a, LbAdd, 0, (Word)L"項目") == i, 4);
    CHECK(read_item(a, LbSet, 8) == 8 && read_item(a, LbTop, 0) == 4, 5);
    bounds(a, 8, 64, 16);
    H dc = GetDC(a);
    CHECK(dc, 6);
    SendMessageW(a, SetFont, (Word)f, 0);
    CHECK(GetLastError() == 170 && !current(a) && area_height(a) == 80 &&
              read_item(a, LbHeight, 0) == 16,
          7);
    CHECK(ReleaseDC(a, dc), 8);
    SendMessageA(a, SetFont, (Word)f, 0);
    CHECK(current(a) == f && area_height(a) == 72 && read_item(a, LbTop, 0) == 6 &&
              read_item(a, LbCur, 0) == 8,
          12);
    for (int i = 0; i < 3; i++)
        bounds(a, i + 6, i * 24, 24);
    CHECK(!read_item(a, LbSetTop, 1), 13);
    SendMessageW(a, SetFont, 0, 0);
    CHECK(area_height(a) == 64 && read_item(a, LbTop, 0) == 1 && read_item(a, LbCur, 0) == 8, 14);
    bounds(a, 1, 0, 16);
    SendMessageW(b, SetFont, (Word)f, 0);
    CHECK(current(b) == f && area_height(b) == 80 && read_item(b, LbHeight, 0) == 24, 15);
    CHECK(!SendMessageW(c, CbSetHeight, (Word)-1, 11) && area_height(c) == 17, 18);
    SendMessageW(c, SetFont, (Word)f, 0);
    CHECK(current(c) == f && read_item(c, CbHeight, 0) == 24 && read_item(c, CbHeight, -1) == 26 &&
              area_height(c) == 32,
          19);
    SendMessageA(c, SetFont, (Word)a, 1);
    CHECK(GetLastError() == 6 && current(c) == f && area_height(c) == 32 && !DeleteObject(f), 20);
    CHECK(DestroyWindow(b) && !DeleteObject(f) && DestroyWindow(p) && DeleteObject(f), 21);
    ExitProcess(0);
}
