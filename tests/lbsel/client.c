#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    selection(c);
    note(send(c, SetSel, 1, 2));
    note(send(c, SetSel, 1, -1));
    note(send(c, SelItemRange, 1, code(2, 4)));
    note(send(c, SelItemRangeEx, 1, 4));
    note(msg(c, SetCaret, 3));
    note(msg(c, SetAnchor, 2));
    selection(c);
    indices(c, 4);
    note(msg(c, SetCur, 1));
    selection(c);
    note(msg(c, SetCaret, 5));
    selection(c);
    note(send(c, SetSel, 0, 1));
    selection(c);
    note(msg(c, SetAnchor, 6));
    selection(c);
    indices(c, 8);
    note(msg(c, SetCur, -1));
    selection(c);
    note(msg(c, SetCur, 8));
    selection(c);
    note(msg(c, SetCur, 5));
    selection(c);
    note(msg(c, GetSel, -1));
    note(msg(c, GetSel, 7));
    finish_tree(p);
}
