#include "../lbmeta/api.h"
static U mode;
static Word parent(H h, U m, Word w, Word l) {
    if (m == 0x2e || m == 0x2f) {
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
        if (mode == 3)
            return 200;
        if (mode == 4) {
            msg((H)l, SetCur, 5);
            return -2;
        }
        if (mode == 5) {
            msg((H)l, Reset, 0);
            return 1;
        }
        if (mode == 6) {
            note(!!DestroyWindow((H)l));
            return -1;
        }
    }
    if (m == Command && (w >> 16) == 1) {
        note(777);
        note(msg((H)l, GetCur, 0));
        return 0;
    }
    return basic(h, m, w, l);
}
static void route(U m, U key) {
    H p = open_view(parent), c = list(p, 10, 0x400 | Visible | FreeHeight | LsNotify);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    for (mode = 0; mode < 7; ++mode) {
        if (mode == 6)
            seed(c, 6);
        msg(c, SetCur, 1);
        note(mode);
        note(msg(c, m, key));
        note(!!IsWindow(c));
        if (IsWindow(c))
            snapshot(c);
    }
    finish_tree(p);
}
