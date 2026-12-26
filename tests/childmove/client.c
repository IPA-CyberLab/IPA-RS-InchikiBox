#include "../childfocus/api.h"
static U enabled;
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && (m == 0x46 || m == 0x47)) {
        const Position *p = (void *)l;
        note((m << 24) + (number(p->after) << 16) + p->flags);
        note((p->x & 65535) | ((U)p->y << 16));
        note((p->width & 65535) | ((U)p->height << 16));
    }
    if (enabled && (m == 3 || m == 5)) {
        note(m);
        note(l);
    }
    if (enabled && m == 0x83 && w) {
        const Rect *p = (void *)l;
        note(m);
        bounds(p);
        bounds(p + 1);
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    H r = open_view(proc), a = shown(r, 10), b = shown(r, 20);
    enabled = 1;
    note(!!MoveWindow(a, 7, -3, 64, 20, 1));
    note(!!SetWindowPos(a, 0, 0, 0, 0, 0, 0x13));
    note(!!SetWindowPos(a, b, 0, 0, 0, 0, 0x13));
    note(!!SetWindowPos(a, b, 1, 2, 0, 0, 0x13));
    enabled = 0;
    ShowWindow(r, 8);
    enabled = 1;
    note(!!MoveWindow(a, 9, 5, 60, 26, 0));
    note(!!SetWindowPos(a, 0, 1, 2, 0, 0, 0x11));
    note(!!SetWindowPos(a, 0, 4, 8, 0, 0, 0x15));
    enabled = 0;
    finish_tree(r);
}
