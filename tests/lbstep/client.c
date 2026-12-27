#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, Multi | FreeHeight);
    seed(c, 8);
    send(c, SetHeight, 0, 20);
    U at[] = {4, 0, 7, 6, 1, 4, 6, 0, 7, 7, -1, 1, -1};
    for (U i = 0; i < COUNT(at); i++) {
        note(send(c, SetSel, i < 5 || i == 10 || i == 11, at[i]));
        selection(c);
        note(msg(c, GetTop, 0));
    }
    finish_tree(p);
}
