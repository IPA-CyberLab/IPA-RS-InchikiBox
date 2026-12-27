#include "../lbmeta/api.h"
static U mode;
static Word parent(H h, U m, Word w, Word l) {
    if (m == 0x2e) {
        note(m);
        note(w);
        note(number((H)l));
        note(msg((H)l, GetCur, 0));
        if (mode == 0)
            return -1;
        if (mode == 1)
            return -2;
        if (mode == 2)
            return 4;
        if (mode == 3) {
            note(msg((H)l, SetCur, 5));
            return -2;
        }
        return 0;
    }
    if (m == Command && (w >> 16) == 1) {
        note(777);
        note(msg((H)l, GetCur, 0));
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, 0x400 | Visible | FreeHeight | LsNotify);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    for (mode = 0; mode < 5; ++mode) {
        msg(c, SetCur, 1);
        note(mode);
        note(msg(c, Down, 40));
        snapshot(c);
    }
    finish_tree(p);
}
