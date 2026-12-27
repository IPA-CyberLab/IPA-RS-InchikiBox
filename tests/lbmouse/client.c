#include "../lbmeta/api.h"
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(msg((H)l, GetCur, 0));
        note(number(GetCapture()));
        note(number(GetFocus()));
        return 0;
    }
    return basic(h, m, w, l);
}
static void mouse(H c, U m, U y) {
    note(send(c, m, m == 0x202 ? 0 : 1, code(8, y)));
    note(msg(c, GetCur, 0));
    note(msg(c, GetAnchor, 0));
    note(number(GetFocus()));
    note(number(GetCapture()));
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, Visible | LsNotify | FreeHeight);
    seed(c, 3);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    note(100);
    mouse(c, 0x201, 25);
    mouse(c, 0x202, 25);
    note(101);
    mouse(c, 0x201, 25);
    mouse(c, 0x200, 45);
    mouse(c, 0x202, 45);
    note(102);
    mouse(c, 0x201, 45);
    mouse(c, 0x202, 45);
    note(103);
    mouse(c, 0x203, 45);
    mouse(c, 0x202, 45);
    note(104);
    SetFocus(0);
    finish_tree(p);
}
