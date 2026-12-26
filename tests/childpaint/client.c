#include "../childfocus/api.h"
static int enabled, handled;
static Word proc(H h, U m, Word w, Word l) {
    if (m == 20 && enabled) {
        note(20);
        note(number(h));
        note(!!w);
        return handled;
    }
    if (m == 15 && enabled) {
        note(15);
        note(number(h));
        Paint ps;
        H dc = BeginPaint(h, &ps);
        note(dc && dc == ps.dc);
        note(!!ps.erase);
        bounds(&ps.bounds);
        note(!!GetUpdateRect(h, 0, 0));
        CHECK(EndPaint(h, &ps), 9);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    H r = open_view(proc), a = shown(r, 10), b = shown(r, 20);
    static const Rect one = {3, 4, 27, 21}, two = {-4, 16, 16, 40}, hole = {6, 8, 8, 12};
    ShowWindow(r, 8);
    reset_view(r);
    reset_view(a);
    reset_view(b);
    enabled = 1;
    CHECK(InvalidateRect(a, &one, 0) && InvalidateRect(a, &two, 1) && ValidateRect(a, &hole), 10);
    dirty(a);
    dirty(b);
    dirty(r);
    CHECK(UpdateWindow(a), 11);
    dirty(a);
    handled = 1;
    CHECK(InvalidateRect(b, &two, 1), 12);
    Rect extra;
    note(!!GetUpdateRect(b, &extra, 1));
    bounds(&extra);
    CHECK(UpdateWindow(b), 13);
    dirty(b);
    CHECK(InvalidateRect(a, 0, 0) && UpdateWindow(a), 14);
    enabled = 0;
    finish_tree(r);
}
