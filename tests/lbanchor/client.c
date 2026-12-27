#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | Extended);
    seed(c, 9);
    send(c, SetHeight, 0, 20);
    U set[] = {2, 5, 6, 1, 0, 8, 9, 10, -1, -2, 4};
    for (U i = 0; i < COUNT(set); i++) {
        note(msg(c, SetAnchor, set[i]));
        note(msg(c, GetAnchor, 0));
        note(send(c, SetCaret, set[i], i & 1));
        note(msg(c, GetCaret, 0));
        note(msg(c, GetCur, 0));
        note(msg(c, GetTop, 0));
    }
    note(search(c, InsertString, 0, L"頭"));
    snapshot(c);
    note(msg(c, DeleteString, 2));
    snapshot(c);
    note(msg(c, DeleteString, 4));
    snapshot(c);
    note(msg(c, Reset, 0));
    snapshot(c);
    finish_tree(p);
}
