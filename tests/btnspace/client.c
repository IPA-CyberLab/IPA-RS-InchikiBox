#include "../btnclass/api.h"
static Proc base;
static Word sub(H h, U m, Word w, Word l) {
    if (m == 7 || m == 8 || m == 0x215 || m == SetState || m == SetCheck || m == Command) {
        note(m);
        note(m == 7 || m == 8 ? number((H)w) : w);
        inspect(h);
    }
    return CallWindowProcW(base, h, m, w, l);
}
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        inspect((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), a = button(p, 10, 3 | Notify | Visible);
    ShowWindow(p, 8);
    base = (Proc)SetWindowLongPtrW(a, WindowProc, (Word)sub);
    CHECK(base, 6);
    note(101);
    msg(a, 256, 32);
    note(102);
    msg(a, 257, 32);
    note(103);
    msg(a, 256, 32);
    note(104);
    SetFocus(p);
    note(105);
    SetWindowLongPtrW(a, WindowProc, (Word)base);
    finish_tree(p);
}
