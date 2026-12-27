#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i < 6; i++) {
        H c = list(p, 10 + i, FreeHeight);
        seed(c, 6);
        send(c, SetHeight, 0, 20);
        msg(c, SetCur, 3);
        msg(c, SetAnchor, 1);
        note(msg(c, DeleteString, i));
        snapshot(c);
        note(msg(c, GetSel, 2));
        note(msg(c, GetSel, 3));
    }
    H c = list(p, 18, FreeHeight);
    seed(c, 6);
    send(c, SetHeight, 0, 20);
    msg(c, SetCur, 0);
    msg(c, SetAnchor, 3);
    note(msg(c, DeleteString, 0));
    snapshot(c);
    note(msg(c, SetCaret, 3));
    note(msg(c, SetAnchor, 3));
    note(msg(c, DeleteString, 3));
    snapshot(c);
    finish_tree(p);
}
