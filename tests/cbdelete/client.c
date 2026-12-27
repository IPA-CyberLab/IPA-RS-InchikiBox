#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    seed(c, 6);
    note(msg(c, SetCur, 3));
    U positions[] = {6, 5, 0, 2, 2, 1, 1, -1, 0, 0};
    for (U i = 0; i < COUNT(positions); i++) {
        OBS(msg(c, DeleteString, positions[i]));
        snapshot(c);
        label(c);
    }
    finish_tree(p);
}
