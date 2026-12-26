#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic), h = button(p, 10, 6 | Visible | Notify | Tab);
    msg(h, SetCheck, 2);
    U styles[] = {1, 0, 2, 3, 9, 4, 7, 6, 0x2003, 0x10001};
    for (U i = 0; i < COUNT(styles); i++) {
        note(msg(h, SetStyle, styles[i]));
        note(style(h));
        note(msg(h, DlgCode, 0));
        note(state(h));
        note(check(h));
    }
    finish_tree(p);
}
