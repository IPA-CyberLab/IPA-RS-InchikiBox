#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        inspect((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
static void send(H a, U m) {
    msg(a, m, 0);
    inspect(a);
}
void start(void) {
    H p = open_view(proc), a = button(p, 10, 3 | Visible);
    ShowWindow(p, 8);
    send(a, 0x201);
    send(a, 0x1f);
    send(a, 0x202);
    send(a, 0x201);
    ReleaseCapture();
    inspect(a);
    send(a, 0x202);
    send(a, 0x201);
    SetFocus(p);
    inspect(a);
    send(a, 0x202);
    send(a, 0x201);
    EnableWindow(a, 0);
    inspect(a);
    send(a, 0x202);
    EnableWindow(a, 1);
    msg(a, 256, 32);
    ReleaseCapture();
    inspect(a);
    send(a, 0x101);
    msg(a, 257, 32);
    inspect(a);
    msg(a, SetState, 1);
    send(a, 0x1f);
    send(a, 0x202);
    SetFocus(a);
    msg(a, SetState, 1);
    SetFocus(p);
    inspect(a);
    finish_tree(p);
}
