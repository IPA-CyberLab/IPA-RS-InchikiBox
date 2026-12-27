#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, Visible);
    seed(c, 9);
    send(c, SetHeight, 0, 20);
    focus_combo(p, c);
    U keys[] = {40, 40, 38, 38, 38, 39, 37, 34, 34, 35, 40, 33, 36, 32, 13, 9, 27};
    for (U i = 0; i < COUNT(keys); i++)
        key(c, keys[i]);
    SetFocus(0);
    finish_tree(p);
}
