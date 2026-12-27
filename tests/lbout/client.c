#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, Multi | FreeHeight);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    int at[] = {-2, 7, 9, 1, 0, 5, 6, 9, 14, -1, 3, 3};
    for (U i = 0; i < COUNT(at); i++) {
        note(send(c, SetCaret, at[i], i % 2));
        note(msg(c, GetCaret, 0));
        note(msg(c, GetTop, 0));
        note(msg(c, SetAnchor, at[i]));
        note(msg(c, GetAnchor, 0));
        note(msg(c, GetCur, 0));
    }
    finish_tree(p);
}
