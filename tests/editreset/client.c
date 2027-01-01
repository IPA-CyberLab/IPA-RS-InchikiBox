// Observe the origin and the advance separately after WM_SETFONT(NULL).
// Record relations to GDI, never a system font name or handle.
#include "../editfont/api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
typedef struct {
    int x, advance, height, inset;
    U margins;
} Layout;
static void field(U value) {
    if (pos)
        append(",");
    number(value);
}
static Layout read(H h, int multi) {
    Rect r = area(h);
    int x = (short)pos_at(h, 0);
    int height = multi ? (short)(pos_at(h, 6) >> 16) : r.bottom - r.y;
    return (Layout){x, (short)pos_at(h, 2) - x, height, r.x, (U)SendMessageW(h, 0xd4, 0, 0)};
}
static Point measure(H f) {
    H dc = CreateCompatibleDC(0);
    H old = SelectObject(dc, f);
    Point size;
    CHECK(dc && old && GetTextExtentPoint32W(dc, L"AA", 2, &size), 4);
    CHECK(SelectObject(dc, old) == f && DeleteDC(dc), 5);
    return size;
}
static void inspect(H p, H f, H stock, int multi) {
    Point large = measure(f), system = measure(stock);
    H h = child(p, 1, L"EDIT", multi ? L"AA日A\r\nA日" : L"AA日A",
                AutoH | (multi ? Multi | AutoV : 0), 0, 0, 156, 76);
    Layout start = read(h, multi);
    SendMessageW(h, Select, 1, 3);
    for (int step = 0; step < 7; step++) {
        H target = step == 1 || step == 4 ? f : step == 3 ? stock : 0;
        if (step == 4)
            SendMessageW(h, Margins, 3, 0x50003);
        if (step == 6)
            SendMessageW(h, Margins, 3, 0xffffffff);
        else if (step & 1)
            SendMessageA(h, SetFont, (Word)target, 0);
        else if (step)
            SendMessageW(h, SetFont, (Word)target, 0);
        Layout z = read(h, multi);
        field(current(h) == target);
        field(z.x == start.x);
        field(z.x == z.inset);
        field(z.advance == start.advance);
        field(z.advance == large.x);
        field(z.advance == system.x);
        field(z.height == start.height);
        field(z.height == large.y);
        field(z.height == system.y);
        field(z.margins == start.margins);
        field(z.margins == 0x50003);
        field(z.x == (int)(W)z.margins);
    }
    CHECK(DestroyWindow(h), 6);
}
void start(void) {
    H p = root(DefWindowProcW), f = large_font(), stock = GetStockObject(13);
    CHECK(f && stock, 3);
    inspect(p, f, stock, 0);
    inspect(p, f, stock, 1);
    CHECK(DeleteObject(f) && DestroyWindow(p), 7);
    finish(0);
}
