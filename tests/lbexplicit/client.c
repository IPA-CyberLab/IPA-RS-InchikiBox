#include "../lbmeta/api.h"
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w >> 16);
        note(msg((H)l, GetCur, 0));
        return 0;
    }
    return basic(h, m, w, l);
}
static void hit(H c, int x, int y) {
    note(send(c, 0x201, 1, code(x, y)));
    note(number(GetCapture()));
    note(msg(c, GetCur, 0));
    note(send(c, 0x202, 0, code(x, y)));
    note(number(GetCapture()));
    note(msg(c, GetCur, 0));
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, FreeHeight | Visible | LsNotify);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    hit(c, 10, 7);
    seed(c, 2);
    hit(c, 10, 45);
    hit(c, 10, 7);
    hit(c, 10, 45);
    hit(c, 10, 31);
    hit(c, -3, 8);
    hit(c, 10, -1);
    hit(c, 10, 63);
    SetFocus(0);
    finish_tree(p);
}
