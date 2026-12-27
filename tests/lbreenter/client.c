#include "../lbmeta/api.h"
static U action;
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command) {
        H c = (H)l;
        note(w);
        if ((w >> 16) == 1) {
            note(msg(c, GetCur, 0));
            if (action == 1)
                note(msg(c, SetCur, 3));
            if (action == 2)
                note(msg(c, DeleteString, msg(c, GetCur, 0)));
            if (action == 3)
                note(msg(c, Reset, 0));
            if (action == 4)
                note(!!DestroyWindow(c));
        }
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, Visible | LsNotify | FreeHeight);
    seed(c, 8);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    for (action = 1; action <= 4; action++) {
        if (action == 4)
            seed(c, 6);
        note(action);
        note(msg(c, Down, 40));
        note(!!IsWindow(c));
        if (IsWindow(c))
            snapshot(c);
    }
    finish_tree(p);
}
