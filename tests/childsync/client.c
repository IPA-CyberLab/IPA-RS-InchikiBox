#include "../childfocus/api.h"
static int enabled;
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && (m == 15 || m == 20))
        note((number(h) << 8) + m);
    return DefWindowProcW(h, m, w, l);
}
static void peek(H h, U action) {
    Message m;
    int ok = PeekMessageW(&m, h, 15, 15, action != 0);
    note(!!ok);
    note(ok && m.msg == 15 ? number(m.hwnd) : 0);
    if (ok && action == 2)
        DispatchMessageW(&m);
}
void start(void) {
    H r = open_view(proc), a = shown(r, 10), b = shown(r, 20), g = shown(a, 30);
    ShowWindow(r, 8);
    reset_view(r);
    reset_view(a);
    reset_view(b);
    reset_view(g);
    enabled = 1;
    CHECK(InvalidateRect(b, 0, 1) && InvalidateRect(g, 0, 1), 8);
    peek(r, 0);
    peek(a, 0);
    peek(b, 0);
    peek(r, 1);
    peek(r, 2);
    peek(r, 2);
    peek(r, 2);
    CHECK(InvalidateRect(g, 0, 1) && InvalidateRect(a, 0, 1) && InvalidateRect(r, 0, 1), 9);
    note(200);
    CHECK(UpdateWindow(a), 10);
    peek(r, 2);
    peek(r, 2);
    peek(r, 2);
    peek(r, 2);
    note(300);
    CHECK(InvalidateRect(r, 0, 0), 11);
    note(!!GetUpdateRect(a, 0, 0));
    note(!!GetUpdateRect(b, 0, 0));
    note(!!GetUpdateRect(g, 0, 0));
    CHECK(UpdateWindow(r), 12);
    peek(r, 0);
    enabled = 0;
    finish_tree(r);
}
