#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    note(send(c, SetHeight, 0, 18));
    note(send(c, SetHeight, -1, 18));
    seed(c, 20);
    snapshot(c);
    U indexes[] = {0, 1, 5, 16, 18, 19, 20, 21, -1, -2};
    for (U i = 0; i < COUNT(indexes); i++) {
        note(msg(c, SetTop, indexes[i]));
        note(msg(c, GetTop, 0));
        note(msg(c, SetCur, indexes[i]));
        note(msg(c, GetCur, 0));
        note(msg(c, GetTop, 0));
    }
    finish_tree(p);
}
