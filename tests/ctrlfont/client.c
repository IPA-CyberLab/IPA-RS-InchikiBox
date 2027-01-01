// Compare identities only. Do not save values of system font handles.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U b) {
    if (pos)
        append(",");
    number(b);
}
static void inspect(H p, const W *name, U style, H first, H stock) {
    H a = child(p, 1, name, L"例", style, 2, 3, 120, 48);
    H b = child(p, 2, name, L"例", style, 2, 53, 120, 35);
    Rect before, after;
    CHECK(GetClientRect(a, &before), 3);
    H init = current(a);
    field(!init);
    field(current(b) == init);
    SendMessageW(a, SetFont, (Word)first, 0);
    field(current(a) == first);
    field((H)SendMessageA(a, GetFont, 0, 0) == first);
    field(current(b) == init);
    CHECK(GetClientRect(a, &after), 4);
    field(before.right == after.right && before.bottom == after.bottom);
    SendMessageA(a, SetFont, (Word)stock, 1);
    field(current(a) == stock);
    SendMessageW(b, SetFont, (Word)first, 1);
    field(current(b) == first);
    CHECK(DestroyWindow(b), 5);
    field(current(a) == stock);
    SendMessageW(a, SetFont, 0, 0);
    field(!current(a));
    field(current(a) == init);
    CHECK(DestroyWindow(a), 6);
}
void start(void) {
    H p = root(DefWindowProcW);
    H f = large_font(), stock = GetStockObject(17);
    CHECK(f && stock, 7);
    inspect(p, L"BUTTON", 0, f, stock);
    inspect(p, L"STATIC", 0, f, stock);
    inspect(p, L"EDIT", 128, f, stock);
    inspect(p, L"LISTBOX", 1, f, stock);
    inspect(p, L"COMBOBOX", 3, f, stock);
    field(!!DeleteObject(f));
    CHECK(DestroyWindow(p), 8);
    finish(0);
}
