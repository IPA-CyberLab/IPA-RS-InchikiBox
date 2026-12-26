#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(number((H)l));
        inspect((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), a = button(p, 10, Notify | Visible),
      b = button(p, 11, 3 | Notify | Visible), c = button(p, 12, 3 | Visible);
    ShowWindow(p, 8);
    SetFocus(a);
    note(100);
    SetFocus(b);
    note(101);
    msg(b, Click, 0);
    note(102);
    SetFocus(c);
    note(103);
    msg(a, Click, 0);
    note(104);
    msg(c, Click, 0);
    note(105);
    msg(b, 0x203, 0);
    note(106);
    SetFocus(0);
    finish_tree(p);
}
