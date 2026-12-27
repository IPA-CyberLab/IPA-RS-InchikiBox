#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    H c = list(p, 10, FreeHeight);
    seed(c, 10);
    send(c, SetHeight, 0, 20);
    for (int i = 0; i < 3; i++) {
        msg(c, SetTop, 3);
        int height = 60 + i * 2;
        note(!!MoveWindow(c, 0, 0, 84, height, 0));
        int pos[] = {-21, -20, -19, -1, 0, 20, 59, 60, 61, 62, 63, 64, 65, 81, 120};
        for (U j = 0; j < COUNT(pos); j++)
            note(send(c, FromPoint, 0, code(2, pos[j])));
        note(msg(c, GetTop, 0));
        note(msg(c, SetCaret, 6));
        note(msg(c, GetTop, 0));
        note(send(c, SetCaret, 9, 1));
        note(msg(c, GetTop, 0));
        msg(c, SetTop, 3);
        note(send(c, SetCaret, 6, 1));
        note(msg(c, GetTop, 0));
    }
    finish_tree(p);
}
