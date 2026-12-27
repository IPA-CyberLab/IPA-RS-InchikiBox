#include "../cbmeta/api.h"
static U action;
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command && (w >> 16) == 1) {
        H c = (H)l;
        U task = action;
        action = 0;
        note(200 + task);
        note(msg(c, GetCur, 0));
        if (task == 1)
            note(msg(c, SetCur, 3));
        if (task == 2)
            note(msg(c, DeleteString, 0));
        if (task == 3)
            note(msg(c, Reset, 0));
        label(c);
    }
    return commands(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = combo(p, 10, Visible);
    seed(c, 6);
    focus_combo(p, c);
    for (U i = 1; i <= 3; i++) {
        note(100 + i);
        action = i;
        key(c, 40);
        snapshot(c);
        label(c);
    }
    SetFocus(0);
    finish_tree(p);
}
