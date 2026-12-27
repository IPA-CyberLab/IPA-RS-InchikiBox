#include "../lbmeta/api.h"
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(number(GetFocus()));
        note(number((H)l));
        note(msg((H)l, GetCur, 0));
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, FreeHeight | Visible | LsNotify),
      d = list(p, 11, FreeHeight | Visible);
    seed(c, 3);
    seed(d, 3);
    ShowWindow(p, 8);
    note(101);
    SetFocus(c);
    snapshot(c);
    note(102);
    SetFocus(d);
    snapshot(d);
    note(103);
    SetFocus(c);
    note(msg(c, SetCur, 2));
    note(msg(c, GetCaret, 0));
    note(104);
    SetFocus(0);
    note(number(GetFocus()));
    note(105);
    SetFocus(d);
    note(number(GetFocus()));
    note(106);
    EnableWindow(d, 0);
    note(number(GetFocus()));
    note(107);
    SetFocus(c);
    note(!!DestroyWindow(c));
    note(number(GetFocus()));
    finish_tree(p);
}
