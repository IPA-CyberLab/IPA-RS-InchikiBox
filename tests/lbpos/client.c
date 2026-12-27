#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    U at[] = {3, 1, 6, 9, 7, -1, -2};
    for (U i = 0; i < COUNT(at); i++) {
        note(msg(c, SetCaret, at[i]));
        snapshot(c);
    }
    note(msg(c, SetCur, 4));
    snapshot(c);
    note(msg(c, SetCaret, 4));
    snapshot(c);
    note(msg(c, SetCaret, 0));
    snapshot(c);
    note(msg(c, SetCur, 7));
    snapshot(c);
    note(msg(c, SetCur, -2));
    snapshot(c);
    note(msg(c, SetCur, -1));
    snapshot(c);
    finish_tree(p);
}
