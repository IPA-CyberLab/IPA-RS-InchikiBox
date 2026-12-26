#include "../btnclass/api.h"
static Proc base;
static Word wrapper(H h, U m, Word w, Word l) {
    if (m == Click || (m >= 0x200 && m <= 0x203) || m == SetCheck || m == SetState || m == 7 ||
        m == 0x215) {
        note(m);
        note(m == 7 || m == 0x215 ? number((H)w) : w);
        note(m == 0x215 ? number((H)l) : l);
    }
    return CallWindowProcW(base, h, m, w, l);
}
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(m);
        note(w);
        note(number((H)l));
        inspect((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), h = button(p, 10, 6 | Visible);
    ShowWindow(p, 8);
    base = (Proc)SetWindowLongPtrW(h, WindowProc, (Word)wrapper);
    CHECK(base, 4);
    note(base == (Proc)GetClassLongPtrW(h, ClassProc));
    note(msg(h, Click, 0));
    note(msg(h, Click, 0));
    note((Proc)SetWindowLongPtrW(h, WindowProc, (Word)base) == wrapper);
    note(state(h));
    finish_tree(p);
}
