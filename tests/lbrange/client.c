#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | Multi);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    U ranges[][3] = {{1, 1, 3}, {0, 2, 4},  {1, 6, 3}, {1, 5, -1}, {0, 4, 9},
                     {1, 0, 7}, {0, 0, -1}, {1, 1, 1}, {1, -1, 3}, {1, 0, 65535}};
    for (U i = 0; i < COUNT(ranges); i++) {
        note(send(c, SelItemRange, ranges[i][0], code(ranges[i][1], ranges[i][2])));
        selection(c);
    }
    note(send(c, SetSel, 1, -1));
    selection(c);
    note(send(c, SetSel, 0, -1));
    selection(c);
    note(send(c, SetSel, 2, 2));
    selection(c);
    indices(c, 0);
    finish_tree(p);
}
