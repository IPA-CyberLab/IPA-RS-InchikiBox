#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 8);
    send(c, SetHeight, 0, 20);
    note(msg(c, SetCur, 4));
    snapshot(c);
    U at[] = {1, 3, 5, 1, 3, 0, 1, 0, 0, -1, 0};
    for (U i = 0; i < COUNT(at); i++) {
        note(msg(c, DeleteString, at[i]));
        snapshot(c);
    }
    seed(c, 3);
    snapshot(c);
    note(msg(c, SetCur, 2));
    note(msg(c, DeleteString, 2));
    snapshot(c);
    finish_tree(p);
}
