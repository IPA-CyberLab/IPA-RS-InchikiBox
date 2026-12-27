#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    note(send(c, SetHeight, 0, 20));
    seed(c, 10);
    U at[] = {0, 4, 6, 7, 8, 9, 10, 26, -1, 0, 3};
    for (U i = 0; i < COUNT(at); ++i) {
        note(msg(c, SetTop, at[i]));
        note(msg(c, GetTop, 0));
    }
    U sel[] = {4, 5, 8, 6, 2, 1, 9, 10, -1, -2, 7};
    for (U i = 0; i < COUNT(sel); ++i) {
        note(msg(c, SetCur, sel[i]));
        snapshot(c);
    }
    finish_tree(p);
}
