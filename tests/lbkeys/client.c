#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | Visible);
    seed(c, 9);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    U keys[] = {40, 40, 38, 38, 38, 39, 37, 34, 34, 35, 40, 33, 36, 32, 13, 9, 27};
    for (U i = 0; i < COUNT(keys); i++) {
        note(msg(c, Down, keys[i]));
        note(msg(c, Up, keys[i]));
        note(msg(c, GetCur, 0));
        note(msg(c, GetTop, 0));
        note(msg(c, GetAnchor, 0));
    }
    finish_tree(p);
}
