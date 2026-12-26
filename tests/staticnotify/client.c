#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(number((H)l));
        note(pack(GetFocus(), GetCapture(), 0, 0));
        return 0;
    }
    return basic(h, m, w, l);
}
static void test(H p, U n, U style) {
    H c = ctrl(p, n, L"static", L"表示", style | Visible);
    note(SendMessageW(c, 0x201, 1, 0));
    note(SendMessageW(c, 0x202, 0, 0));
    note(SendMessageW(c, 0x203, 1, 0));
    note(!!EnableWindow(c, 0));
    note(SendMessageW(c, 0x201, 1, 0));
    note(!!EnableWindow(c, 1));
    note(!!DestroyWindow(c));
}
void start(void) {
    H p = open_view(proc);
    test(p, 10, 0);
    test(p, 11, 0x100);
    test(p, 12, 4 | 0x100);
    ShowWindow(p, 8);
    test(p, 13, 0x100);
    finish_tree(p);
}
