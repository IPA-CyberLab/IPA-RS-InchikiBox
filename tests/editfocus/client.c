#include "../editmeta/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(number(GetFocus()));
        note(sel((H)l));
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), h = edit(p, 10, L"abcd", Visible), g = edit(p, 11, L"かな", Visible);
    ShowWindow(p, 8);
    note(100);
    SetFocus(h);
    choose(h, 1, 3);
    note(101);
    SetFocus(g);
    note(102);
    SetFocus(h);
    note(103);
    type(h, L"x");
    snap(h);
    note(104);
    EnableWindow(h, 0);
    note(number(GetFocus()));
    inner(h);
    EnableWindow(h, 1);
    note(105);
    SetFocus(g);
    note(106);
    CHECK(DestroyWindow(g), 8);
    note(number(GetFocus()));
    finish_tree(p);
}
