#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i <= 9; i++)
        if (i != 8) {
            H c = button(p, 10 + i, i);
            note(msg(c, SetState, 1));
            note(state(c));
            msg(c, SetCheck, 1);
            note(state(c));
            note(msg(c, SetState, 0));
            note(state(c));
            note(msg(c, SetState, 2));
            note(state(c));
            note(msg(c, SetState, 0x10000));
            note(state(c));
        }
    finish_tree(p);
}
