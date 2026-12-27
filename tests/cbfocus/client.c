#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(commands), c = combo(p, 10, Visible);
    H d = combo(p, 11, Visible);
    seed(c, 5);
    seed(d, 5);
    ShowWindow(p, 8);
    note(101);
    SetFocus(c);
    note(102);
    SetFocus(c);
    note(103);
    SetFocus(d);
    note(104);
    SetFocus(0);
    note(105);
    SetFocus(c);
    note(106);
    EnableWindow(c, 0);
    note(107);
    SetFocus(0);
    note(108);
    finish_tree(p);
}
