// Compare positions relative to the font actually returned by GDI. The
// reference machine may realize a different face or apply different insets.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U b) {
    if (pos)
        append(",");
    number(b);
}
static void inspect(H p, H f, Point a, Point b, int multi) {
    H c = child(p, 1, L"EDIT", multi ? L"AA日A\r\nA日" : L"AA日A",
                AutoH | (multi ? Multi | AutoV : 0), 0, 0, 156, 76);
    U before = pos_at(c, 2);
    H initial = current(c);
    Rect r;
    CHECK(GetClientRect(c, &r), 3);
    SendMessageW(c, Select, 1, 3);
    SendMessageA(c, SetFont, (Word)f, 0);
    field(current(c) == f);
    field((H)SendMessageA(c, GetFont, 0, 0) == f);
    field((U)SendMessageW(c, Selection, 0, 0) == 0x30001);
    field(SendMessageW(c, Lines, 0, 0) == (multi ? 2u : 1u));
    Rect after;
    CHECK(GetClientRect(c, &after), 4);
    field(after.right == r.right && after.bottom == r.bottom);
    Rect box = area(c);
    field(box.bottom - box.y >= a.y);
    field((box.bottom - box.y) % a.y == 0);
    U first = pos_at(c, 0), second = pos_at(c, 1), last = pos_at(c, 3);
    field((short)first == box.x);
    field((short)second - (short)first == a.x);
    field((short)last - (short)first == b.x);
    field((second >> 16) == (first >> 16));
    field(index_at(c, (short)second + 1, (first >> 16) + 1) == 1);
    if (multi) {
        U next = pos_at(c, 6);
        field((short)next == (short)first);
        field((int)(next >> 16) - (int)(first >> 16) == a.y);
        field(index_at(c, (short)next + 1, (next >> 16) + 1) == 0x10006);
    }
    SendMessageW(c, SetFont, 0, 0);
    field(current(c) == initial);
    field(pos_at(c, 2) == before);
    field((U)SendMessageW(c, Selection, 0, 0) == 0x30001);
    CHECK(DestroyWindow(c), 5);
}
void start(void) {
    H p = root(DefWindowProcW), f = large_font(), dc = CreateCompatibleDC(0);
    H old = SelectObject(dc, f);
    Point a, b;
    CHECK(old && GetTextExtentPoint32W(dc, L"A", 1, &a) &&
              GetTextExtentPoint32W(dc, L"AA日", 3, &b) && a.y > 0,
          6);
    CHECK(SelectObject(dc, old) == f && DeleteDC(dc), 7);
    inspect(p, f, a, b, 0);
    inspect(p, f, a, b, 1);
    CHECK(DeleteObject(f) && DestroyWindow(p), 8);
    finish(0);
}
