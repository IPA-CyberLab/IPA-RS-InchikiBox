#include "../childfocus/api.h"
static unsigned paints, erases;
static Word proc(H h, U m, Word w, Word l) {
    if (m == 15)
        paints = paints * 64 + number(h);
    if (m == 20)
        erases = erases * 64 + number(h);
    return DefWindowProcW(h, m, w, l);
}
static void check(H a, H b) {
    dirty(a);
    dirty(b);
    note(paints);
    note(erases);
    reset_view(a);
    reset_view(b);
    paints = erases = 0;
}
void start(void) {
    H r = start_tree(proc, proc), a = item(r, 10);
    ShowWindow(r, 8);
    reset_view(r);
    paints = erases = 0;
    ShowWindow(a, 8);
    check(r, a);
    CHECK(MoveWindow(a, 13, 9, 20, 16, 0), 8);
    check(r, a);
    CHECK(MoveWindow(a, 26, 12, 20, 16, 1), 9);
    check(r, a);
    CHECK(MoveWindow(a, 26, 12, 33, 10, 1), 10);
    check(r, a);
    ShowWindow(a, 0);
    check(r, a);
    ShowWindow(a, 1);
    check(r, a);
    CHECK(DestroyWindow(a), 11);
    dirty(r);
    note(paints);
    note(erases);
    finish_tree(r);
}
