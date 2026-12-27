#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(commands), c = combo(p, 10, Visible);
    seed(c, 5);
    note(msg(c, SetCur, 1));
    focus_combo(p, c);
    note(101);
    note(msg(c, ShowDrop, 1));
    snapshot(c);
    note(102);
    key(c, 40);
    note(103);
    key(c, 40);
    note(104);
    key(c, 27);
    note(105);
    note(msg(c, Char, 27));
    snapshot(c);
    note(106);
    SetFocus(0);
    finish_tree(p);
}
