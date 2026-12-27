#include "../lbmeta/api.h"
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command) {
        H c = (H)l;
        note(w);
        note(msg(c, GetCur, 0));
        note(msg(c, GetCaret, 0));
        note(msg(c, GetAnchor, 0));
        note(msg(c, GetTop, 0));
        note(GetFocus() == c);
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, FreeHeight | Visible | LsNotify);
    seed(c, 8);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    note(101);
    SetFocus(c);
    note(102);
    note(msg(c, SetCur, 4));
    note(search(c, SelectString, -1, L"c"));
    U keys[] = {40, 35, 40, 36, 38, 34, 32};
    for (U i = 0; i < COUNT(keys); i++) {
        note(201 + i);
        note(msg(c, Down, keys[i]));
        msg(c, Up, keys[i]);
    }
    note(301);
    note(msg(c, Char, 'b'));
    note(302);
    note(msg(c, DeleteString, 1));
    note(303);
    note(msg(c, Reset, 0));
    note(304);
    SetFocus(0);
    finish_tree(p);
}
