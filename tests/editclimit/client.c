#include "../editclip/api.h"
static U order;
static Word proc(H p, U m, Word w, Word l) {
    if (m == Command) {
        order = order * 129 + (w >> 16);
        return 0;
    }
    return basic(p, m, w, l);
}
void start(void) {
    H p = blank(proc), a = edit(p, 1, L"Abあ1２", 0);
    put(a);
    U styles[] = {0, Number, Lower, Upper};
    for (U i = 0; i < COUNT(styles); i++) {
        H b = edit(p, 2 + i, L"B3", styles[i]);
        msg(b, Limit, 4);
        choose(b, 1, 2);
        order = 0;
        note(msg(b, Paste, 0));
        note(order);
        snap(b);
        choose(b, 1, 1);
        order = 0;
        note(msg(b, Paste, 0));
        note(order);
        snap(b);
        note(msg(b, Undo, 0));
        snap(b);
    }
    finish(p);
}
