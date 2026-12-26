#include "../btnclass/api.h"
static U depth, action;
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        inspect((H)l);
        if (!depth++) {
            if (action == 1)
                msg((H)l, Click, 0);
            if (action == 2)
                msg((H)l, SetCheck, 2);
            if (action == 3)
                note(!!DestroyWindow((H)l));
        }
        depth--;
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), c = button(p, 10, 6 | Visible);
    ShowWindow(p, 8);
    for (action = 1; action <= 3; action++) {
        note(msg(c, Click, 0));
        note(!!IsWindow(c));
        if (IsWindow(c))
            inspect(c);
    }
    finish_tree(p);
}
