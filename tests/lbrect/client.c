#include "../lbmeta/api.h"
static void item_box(H c, U at) {
    Rect r = {41, 42, 43, 44};
    note(send(c, GetRect, at, (Word)&r));
    bounds(&r);
}
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    note(send(c, SetHeight, 0, 20));
    item_box(c, 0);
    item_box(c, -1);
    seed(c, 7);
    U at[] = {0, 1, 2, 3, 6, 7, -1};
    for (U i = 0; i < COUNT(at); i++)
        item_box(c, at[i]);
    note(msg(c, SetTop, 4));
    for (U i = 0; i < COUNT(at); i++)
        item_box(c, at[i]);
    note(msg(c, GetTop, 0));
    note(msg(c, GetHeight, 4));
    finish_tree(p);
}
