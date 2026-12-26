#include "../childfocus/api.h"
static int enabled;
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && m == 20) {
        note(200 + number(h));
        return 1;
    }
    if (enabled && m == 15) {
        Paint ps;
        note(number(h));
        H dc = BeginPaint(h, &ps);
        CHECK(dc, 9);
        bounds(&ps.bounds);
        CHECK(EndPaint(h, &ps), 10);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    H r = start_tree(proc, proc), a = shown(r, 10);
    H b = add(r, 20, L"重なり", 35, 12, 50, 32, Visible, 0);
    static const Rect one = {32, 18, 42, 31};
    ShowWindow(r, 8);
    reset_view(r);
    reset_view(a);
    reset_view(b);
    enabled = 1;
    CHECK(InvalidateRect(a, 0, 0), 11);
    dirty(b);
    CHECK(UpdateWindow(r), 12);
    note(301);
    CHECK(InvalidateRect(b, 0, 1), 13);
    dirty(a);
    CHECK(UpdateWindow(r), 14);
    note(302);
    CHECK(InvalidateRect(r, &one, 0), 15);
    dirty(r);
    dirty(a);
    dirty(b);
    CHECK(UpdateWindow(r), 16);
    enabled = 0;
    finish_tree(r);
}
