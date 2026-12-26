#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(number((H)l));
        note(state((H)l));
        note(pack(GetFocus(), GetCapture(), 0, 0));
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc);
    for (U i = 0; i <= 9; i++)
        if (i != 8) {
            H c = button(p, i + 10, i);
            note(msg(c, Click, 0));
            note(state(c));
            note(number(GetFocus()));
        }
    H d = button(p, 25, 3 | Disable);
    note(msg(d, Click, 0));
    inspect(d);
    H t = button(p, 30, 6);
    for (U i = 0; i < 3; i++) {
        note(msg(t, Click, 0));
        note(state(t));
    }
    finish_tree(p);
}
