#include "../childfocus/api.h"
static int enabled;
static void check(H dc) {
    Rect r;
    note(GetClipBox(dc, &r));
    bounds(&r);
    note(!!PtVisible(dc, 0, 0));
    note(!!PtVisible(dc, 4, 3));
    note(!!PtVisible(dc, 5, 4));
    note(!!PtVisible(dc, 9, 8));
    note(!!PtVisible(dc, 19, 16));
    note(!!PtVisible(dc, 24, 18));
    note(!!PtVisible(dc, 25, 19));
    note(!!PtVisible(dc, 30, 28));
    note(!!PtVisible(dc, 36, 30));
    note(!!PtVisible(dc, -1, 2));
}
static Word proc(H h, U m, Word w, Word l) {
    if (m == 15 && enabled) {
        Paint ps;
        H dc = BeginPaint(h, &ps);
        CHECK(dc, 9);
        bounds(&ps.bounds);
        check(dc);
        CHECK(EndPaint(h, &ps), 10);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    H r = open_view(proc), a = shown(r, 10);
    H g = add(a, 20, L"下", -5, -4, 36, 30, Visible, 0);
    H f = add(a, 30, L"右", 25, 13, 36, 30, Visible, 0);
    static const Rect hole = {8, 6, 12, 10};
    ShowWindow(r, 8);
    reset_view(r);
    reset_view(a);
    reset_view(g);
    reset_view(f);
    H dc = GetDC(g);
    CHECK(dc, 11);
    check(dc);
    CHECK(ReleaseDC(g, dc), 12);
    dc = GetDC(f);
    CHECK(dc, 13);
    check(dc);
    CHECK(ReleaseDC(f, dc), 14);
    enabled = 1;
    CHECK(InvalidateRect(g, 0, 1) && ValidateRect(g, &hole), 15);
    dirty(g);
    CHECK(UpdateWindow(g) && InvalidateRect(f, 0, 0), 16);
    dirty(f);
    CHECK(UpdateWindow(f), 17);
    enabled = 0;
    finish_tree(r);
}
