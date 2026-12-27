#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | NoSel | Visible);
    seed(c, 6);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    selection(c);
    note(msg(c, SetCur, 3));
    selection(c);
    note(send(c, SetSel, 1, 1));
    selection(c);
    note(msg(c, SetCaret, 4));
    selection(c);
    note(msg(c, Down, 38));
    selection(c);
    note(search(c, SelectString, -1, L"b"));
    selection(c);
    note(send(c, 0x201, 1, code(5, 12)));
    selection(c);
    note(send(c, 0x202, 0, code(5, 12)));
    selection(c);
    note(msg(c, GetTop, 0));
    note(msg(c, GetSel, 0));
    note(msg(c, GetSel, 1));
    finish_tree(p);
}
