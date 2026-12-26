#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i <= 9; i++)
        if (i != 8) {
            H c = button(p, i + 10, i | Visible);
            note(number(SetFocus(c)));
            inspect(c);
            msg(c, SetState, 1);
            inspect(c);
            note(number(SetFocus(p)));
            inspect(c);
        }
    finish_tree(p);
}
