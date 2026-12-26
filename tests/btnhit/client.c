#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    for (unsigned i = 0; i < 10; i++)
        if (i != 8) {
            H c = button(p, 10 + i, i | Visible);
            note(SendMessageW(c, 0x84, 0, 0));
            note(SendMessageW(c, 0x84, 0, 0xffa6ff74));
            note(msg(c, 0x31, 0) == 0);
            note(check(c));
            note(!!EnableWindow(c, 0));
            note(msg(c, Click, 0));
            note(state(c));
            note(number(GetFocus()));
        }
    finish_tree(p);
}
