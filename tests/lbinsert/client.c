#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 3);
    note(msg(c, SetCur, 1));
    snapshot(c);
    U at[] = {1, 0, 4, 6, -1, 30, -2};
    for (U i = 0; i < COUNT(at); i++) {
        note(search(c, InsertString, at[i], L"追"));
        snapshot(c);
    }
    for (U i = 0; i < msg(c, GetCount, 0); i++)
        note(letter(c, i));
    note(msg(c, SetCur, -1));
    note(search(c, InsertString, 0, L"頭"));
    snapshot(c);
    note(msg(c, GetSel, 0));
    finish_tree(p);
}
