#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U keys[] = {33, 34, 35, 36, 37, 38, 39, 40, 32, 13};
    for (U i = 0; i < COUNT(keys); i++) {
        H c = list(p, 10 + i, FreeHeight);
        seed(c, 8);
        send(c, SetHeight, 0, 20);
        note(msg(c, Down, keys[i]));
        snapshot(c);
        msg(c, Up, keys[i]);
    }
    H c = list(p, 24, FreeHeight);
    seed(c, 5);
    send(c, SetHeight, 0, 20);
    msg(c, SetCaret, 3);
    note(msg(c, Down, 38));
    snapshot(c);
    msg(c, SetCur, -1);
    note(msg(c, Down, 40));
    snapshot(c);
    msg(c, SetCur, -1);
    note(msg(c, Char, 'd'));
    snapshot(c);
    finish_tree(p);
}
