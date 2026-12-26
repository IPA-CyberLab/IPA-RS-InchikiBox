#include "../childfocus/api.h"
static int enabled;
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && (m == 7 || m == 8 || m == 10 || m == 0x1f)) {
        note(m + (number(h) << 8) + (number(GetFocus()) << 16) +
             ((m == 7 || m == 8 ? number((H)w) : (U)w) << 24));
    }
    return DefWindowProcW(h, m, w, l);
}
static H top, mid, leaf;
static void state(U ok) {
    note(ok);
    note(pack(GetActiveWindow(), GetFocus(), 0, 0));
    note(!!IsWindowEnabled(mid) + 2 * !!IsWindowEnabled(leaf) + 4 * !!IsWindowVisible(mid) +
         8 * !!IsWindowVisible(leaf));
}
static void focus(H h) {
    SetLastError(MARK);
    H prior = SetFocus(h);
    U err = GetLastError();
    state(number(prior));
    if (!prior && GetFocus() != h)
        note(err);
}
void start(void) {
    top = open_view(proc);
    mid = shown(top, 10);
    leaf = shown(mid, 20);
    ShowWindow(top, 8);
    SetActiveWindow(top);
    enabled = 1;
    focus(leaf);
    state(EnableWindow(mid, 0));
    focus(leaf);
    state(EnableWindow(mid, 1));
    focus(leaf);
    state(EnableWindow(leaf, 0));
    focus(leaf);
    state(EnableWindow(leaf, 1));
    focus(leaf);
    state(!!ShowWindow(leaf, 0));
    focus(leaf);
    state(!!ShowWindow(leaf, 8));
    focus(leaf);
    state(!!ShowWindow(mid, 0));
    focus(leaf);
    state(!!ShowWindow(mid, 8));
    enabled = 0;
    finish_tree(top);
}
