#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        inspect((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
static void send(H c, U m, U key, int x) {
    note(SendMessageW(c, m, key, (U)(unsigned short)x | (7u << 16)));
    inspect(c);
}
void start(void) {
    H p = open_view(proc), a = button(p, 10, 3 | Visible);
    ShowWindow(p, 8);
    send(a, 0x202, 0, 5);
    send(a, 0x201, 1, 5);
    send(a, 0x200, 1, 60);
    send(a, 0x200, 1, 59);
    send(a, 0x202, 0, 5);
    send(a, 0x201, 1, 2);
    send(a, 0x200, 1, -1);
    send(a, 0x202, 0, -1);
    send(a, 0x201, 1, 5);
    send(a, 0x202, 0, 63);
    send(a, 0x201, 1, 5);
    send(a, 0x1f, 0, 0);
    send(a, 0x202, 0, 5);
    send(a, 0x201, 1, 4);
    SetCapture(p);
    inspect(a);
    ReleaseCapture();
    send(a, 0x202, 0, 5);
    send(a, 0x203, 1, 3);
    send(a, 0x202, 0, 3);
    finish_tree(p);
}
