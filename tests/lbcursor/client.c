#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i < 2; i++) {
        H c = list(p, 10 + i, i ? Multi : 0);
        note(msg(c, SetCaret, -1));
        snapshot(c);
        note(msg(c, SetCur, 0));
        snapshot(c);
        note(msg(c, SetCur, -1));
        snapshot(c);
        note(msg(c, Reset, 0));
        snapshot(c);
        seed(c, 3);
        snapshot(c);
        note(msg(c, SetCaret, 2));
        snapshot(c);
        note(msg(c, Reset, 0));
        snapshot(c);
    }
    finish_tree(p);
}
