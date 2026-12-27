#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i < 2; i++) {
        H c = list(p, 10 + i, FreeHeight | (i ? Multi : 0));
        seed(c, 9);
        note(send(c, SetHeight, 0, 20));
        if (i) {
            send(c, SetSel, 1, 5);
            msg(c, SetCaret, 5);
        } else
            msg(c, SetCur, 5);
        note(msg(c, SetAnchor, 6));
        note(msg(c, SetTop, 3));
        note(msg(c, SetExtent, 341));
        snapshot(c);
        selection(c);
        note(msg(c, Reset, 0));
        snapshot(c);
        note(msg(c, GetHeight, 0));
        note(msg(c, GetExtent, 0));
        note(append(c, L"桃"));
        snapshot(c);
        selection(c);
    }
    finish_tree(p);
}
