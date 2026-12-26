#include "../childtree/api.h"
static U enable, show;
static Word proc(H h, U m, Word w, Word l) {
    if (m == 10)
        enable = enable * 10 + 1 + !!w;
    if (m == 24)
        show = show * 10 + 1 + !!w;
    return DefWindowProcW(h, m, w, l);
}
static void state(H h) {
    note(GetWindowLongW(h, -16));
    note(!!IsWindowEnabled(h));
    note(!!IsWindowVisible(h));
    note(enable);
    note(show);
}
void start(void) {
    H r = start_tree(basic, proc);
    H a = item(r, 9);
    H b = add(r, 10, L"二番", 10, 1, 50, 18, 0, SkipParent);
    OBS(SetClassLongW(a, 0, 0x1357));
    OBS(GetClassLongW(b, 0));
    OBS(GetClassLongW(r, 0));
    OBS(SetWindowLongW(a, 0, 0x2345));
    OBS(GetWindowLongW(a, 0));
    OBS(GetWindowLongW(b, 0));
    OBS(GetWindowLongW(r, 0));
    OBS(SetWindowLongW(a, -12, 21));
    OBS(GetDlgCtrlID(a));
    note(GetDlgItem(r, 9) == 0);
    note(GetDlgItem(r, 21) == a);
    note(GetDlgItem(r, 10) == b);
    OBS(GetWindowLongW(a, -12));
    note(GetWindowLongPtrW(a, -6) == (Word)owner());
    note(GetWindowLongPtrW(a, -4) == (Word)proc);
    state(a);
    note(!!EnableWindow(a, 0));
    state(a);
    note(!!EnableWindow(a, 0));
    state(a);
    note(!!EnableWindow(a, 1));
    state(a);
    note(!!ShowWindow(a, 5));
    state(a);
    note(!!ShowWindow(a, 5));
    state(a);
    note(!!ShowWindow(a, 0));
    state(a);
    CHECK(DestroyWindow(a), 4);
    note(GetClassLongW(b, 0));
    note(!GetDlgItem(r, 21));
    finish_tree(r);
}
