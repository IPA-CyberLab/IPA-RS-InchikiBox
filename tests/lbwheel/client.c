#include "../lbmeta/api.h"
static Word parent(H h, U m, Word w, Word l) {
    if (m == 0x20a) {
        note(123);
        note(w);
        return 24;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, Visible | FreeHeight);
    seed(c, 20);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    msg(c, SetCur, 4);
    msg(c, SetTop, 5);
    U delta[] = {-120, -120, 120, 120, 60, 60, 240, -480, -120};
    for (U i = 0; i < COUNT(delta); i++) {
        note(send(c, 0x20a, code(0, delta[i]), code(13, 2)));
        note(msg(c, GetTop, 0));
        note(msg(c, GetCur, 0));
    }
    note(send(c, 0x20a, code(4, 120), 0));
    note(msg(c, GetTop, 0));
    note(send(c, 0x20a, code(8, 120), 0));
    note(msg(c, GetTop, 0));
    finish_tree(p);
}
