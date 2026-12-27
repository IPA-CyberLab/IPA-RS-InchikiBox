#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | Multi);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    selection(c);
    U idx[] = {1, 5, 3, 1, 7, -2, 0};
    for (U i = 0; i < COUNT(idx); i++) {
        note(send(c, SetSel, 1, idx[i]));
        selection(c);
        note(msg(c, GetTop, 0));
    }
    indices(c, 2);
    indices(c, 8);
    note(msg(c, SetCur, 2));
    note(msg(c, SetCur, -1));
    selection(c);
    note(search(c, SelectString, -1, L"c"));
    selection(c);
    note(send(c, SetSel, 0, 1));
    selection(c);
    finish_tree(p);
}
