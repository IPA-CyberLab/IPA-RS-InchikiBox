#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(commands), c = combo(p, 10, Visible);
    seed(c, 5);
    note(99);
    focus_combo(p, c);
    note(100);
    note(msg(c, SetCur, 2));
    note(search(c, SelectString, -1, L"b"));
    note(101);
    key(c, 40);
    note(102);
    key(c, 35);
    note(103);
    key(c, 40);
    note(104);
    note(msg(c, Char, 'c'));
    note(105);
    note(msg(c, Char, 'x'));
    note(106);
    note(msg(c, DeleteString, 2));
    note(msg(c, Reset, 0));
    note(107);
    SetFocus(0);
    finish_tree(p);
}
