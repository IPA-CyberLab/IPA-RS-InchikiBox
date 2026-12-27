#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | Extended);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    U ranges[][2] = {{2, 5}, {4, 3},  {3, 3},  {0, 0}, {0, 7},
                     {7, 0}, {2, -1}, {-1, 2}, {3, 5}, {6, 6}};
    for (U i = 0; i < COUNT(ranges); i++) {
        note(send(c, SelItemRangeEx, ranges[i][0], ranges[i][1]));
        selection(c);
    }
    note(search(c, InsertString, 1, L"頭"));
    selection(c);
    note(msg(c, DeleteString, 4));
    selection(c);
    note(msg(c, SetCur, 1));
    selection(c);
    note(send(c, SetSel, 0, 3));
    selection(c);
    indices(c, 8);
    finish_tree(p);
}
