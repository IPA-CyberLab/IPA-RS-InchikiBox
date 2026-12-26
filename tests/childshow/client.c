#include "../childfocus/api.h"
static U enabled;
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && (m == 24 || m == 0x46 || m == 0x47) && GetParent(h)) {
        U flag = m == 24 ? (U)w : ((Position *)l)->flags;
        note((m << 24) | (!!IsWindowVisible(h) << 23) |
             (!!(GetWindowLongW(h, -16) & Visible) << 22) | flag);
    }
    return DefWindowProcW(h, m, w, l);
}
static void show(H h, int command) {
    note(!!ShowWindow(h, command));
    note(!!IsWindowVisible(h) + 2 * !!(GetWindowLongW(h, -16) & Visible));
}
void start(void) {
    H r = open_view(proc);
    enabled = 1;
    H a = shown(r, 10);
    show(a, 8);
    show(a, 5);
    show(a, 0);
    show(a, 0);
    show(a, 1);
    show(r, 8);
    show(a, 8);
    show(a, 5);
    show(a, 0);
    show(a, 0);
    show(a, 8);
    show(a, 0);
    show(a, 5);
    show(r, 0);
    show(a, 0);
    enabled = 0;
    finish_tree(r);
}
