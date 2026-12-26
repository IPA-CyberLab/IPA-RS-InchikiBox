#include "../childtree/api.h"
static void at(H h, int x, int y) {
    Point p = {x, y};
    note(number(ChildWindowFromPoint(h, p)));
    for (U f = 0; f <= 4; f++)
        note(number(ChildWindowFromPointEx(h, p, f)));
}
void start(void) {
    H r = start_tree(basic, basic);
    H a = add(r, 10, L"日本語", 6, 8, 60, 42, Disable, 0);
    H b = add(r, 20, L"二番", 8, 10, 60, 42, Visible, 0);
    H c = add(a, 30, L"日本語", 3, 3, 22, 21, Visible, 0);
    note(number(FindWindowExW(r, 0, child_name, 0)));
    note(number(FindWindowExW(r, a, 0, 0)));
    note(number(FindWindowExW(r, b, 0, 0)));
    note(number(FindWindowExW(r, 0, 0, L"二番")));
    note(number(FindWindowExW(r, 0, L"inchiki子窓", L"日本語")));
    note(number(FindWindowExW(a, 0, child_name, L"日本語")));
    note(number(FindWindowExW(r, 0, child_name, L"なし")));
    note(number(FindWindowExW(r, 0, ATOM(GetClassLongW(c, -32)), 0)));
    note(FindWindowW(child_name, 0) == 0);
    at(r, -1, 0);
    at(r, 0, 0);
    at(r, 6, 8);
    at(r, 13, 13);
    at(r, 66, 13);
    at(r, 68, 52);
    at(r, 127, 71);
    at(r, 128, 71);
    at(a, 3, 3);
    at(a, 1, 1);
    note(!!IsWindowVisible(b));
    note(!!IsWindowVisible(c));
    CHECK(DestroyWindow(a), 4);
    at(r, 13, 13);
    finish_tree(r);
}
