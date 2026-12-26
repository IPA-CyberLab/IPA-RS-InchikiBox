#include "../editmeta/api.h"
static void area(H h) {
    Rect r = {-1, -1, -1, -1}, c = {0, 0, 0, 0};
    note(!!GetClientRect(h, &c));
    note(c.right);
    note(c.bottom);
    note(SendMessageW(h, GetRect, 0, (Word)&r));
    note(r.x);
    note(r.right);
    note(r.y >= 0);
    note(r.bottom > r.y);
}
void start(void) {
    H p = open_view(basic), h = edit(p, 1, L"abc", 0);
    SendMessageW(h, SetMargins, 3, 0x40003);
    area(h);
    Rect r = {7, 0, 50, 15};
    note(SendMessageW(h, SetRect, 0, (Word)&r));
    area(h);
    note(SendMessageW(h, SetRectNP, 0, (Word)&r));
    area(h);
    CHECK(MoveWindow(h, 1, 2, 98, 25, 0), 4);
    area(h);
    note(msg(h, GetMargins, 0));
    note(msg(h, SetRect, 0));
    area(h);
    CHECK(MoveWindow(h, 3, 2, 12, 8, 0), 5);
    area(h);
    finish_tree(p);
}
