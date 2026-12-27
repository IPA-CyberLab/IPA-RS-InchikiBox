#include "../lbmeta/api.h"
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w >> 16);
        note(number(GetCapture()));
        note(msg((H)l, GetCur, 0));
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, Visible | LsNotify | FreeHeight);
    seed(c, 3);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    note(100);
    send(c, 0x201, 1, code(5, 23));
    note(number(GetCapture()));
    snapshot(c);
    note(101);
    note(!!ReleaseCapture());
    note(number(GetCapture()));
    snapshot(c);
    note(102);
    send(c, 0x202, 0, code(5, 23));
    note(number(GetCapture()));
    snapshot(c);
    note(103);
    send(c, 0x201, 1, code(5, 52));
    note(number(GetCapture()));
    snapshot(c);
    note(104);
    msg(c, 0x1f, 0);
    note(number(GetCapture()));
    snapshot(c);
    note(105);
    send(c, 0x202, 0, code(5, 52));
    note(number(GetCapture()));
    snapshot(c);
    note(106);
    send(c, 0x201, 1, code(5, 3));
    SetFocus(p);
    note(number(GetCapture()));
    snapshot(c);
    if (GetCapture())
        ReleaseCapture();
    finish_tree(p);
}
