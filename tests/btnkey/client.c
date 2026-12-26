#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        inspect((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
static void send(H h, U m, U key) {
    note(msg(h, m, key));
    inspect(h);
}
void start(void) {
    H p = open_view(proc), a = button(p, 10, Visible | 3);
    ShowWindow(p, 8);
    send(a, 0x100, 32);
    send(a, 0x101, 32);
    SetFocus(a);
    inspect(a);
    send(a, 0x100, 32);
    send(a, 0x100, 32);
    send(a, 0x101, 32);
    send(a, 0x100, 13);
    send(a, 0x101, 13);
    send(a, 0x102, 32);
    send(a, 0x100, 32);
    send(a, 0x100, 27);
    send(a, 0x101, 32);
    send(a, 0x100, 32);
    SetFocus(p);
    inspect(a);
    send(a, 0x101, 32);
    send(a, 0x100, 32);
    send(a, 0x1f, 0);
    send(a, 0x101, 32);
    finish_tree(p);
}
