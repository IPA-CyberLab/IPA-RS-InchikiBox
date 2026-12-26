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
    paints = erases = 0;
}
void start(void) {
    H r = open_view(proc), a = shown(r, 10);
    static const Rect part = {3, -1, 21, 23};
    CHECK(InvalidateRect(a, &part, 1), 8);
    check(r, a);
    CHECK(UpdateWindow(a), 9);
    check(r, a);
    ShowWindow(r, 8);
    check(r, a);
    CHECK(UpdateWindow(r), 10);
    check(r, a);
    CHECK(InvalidateRect(a, &part, 1), 11);
    check(r, a);
    CHECK(UpdateWindow(r), 12);
    check(r, a);
    CHECK(UpdateWindow(a), 13);
    check(r, a);
    finish_tree(r);
}
