#include "../btnclass/api.h"
static void probe(H h) {
    note(style(h));
    note(msg(h, DlgCode, 0));
    note(msg(h, SetCheck, 1));
    note(check(h));
    note(msg(h, SetCheck, 2));
    note(check(h));
    note(state(h));
    note(style(h));
    note(msg(h, GetImage, 0));
}
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i <= 9; i++)
        if (i != 8)
            probe(button(p, i + 10, i));
    finish_tree(p);
}
