#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    seed(c, 4);
    note(msg(c, SetCur, 2));
    U positions[] = {4, 0, 2, 3, 5, -1, -2, 16, 9};
    for (U i = 0; i < COUNT(positions); i++) {
        W s[2] = {(W)('0' + i), 0};
        OBS(search(c, InsertString, positions[i], s));
        snapshot(c);
        note(letter(c, msg(c, GetCur, 0)));
    }
    for (U i = 0; i < msg(c, GetCount, 0) && i < 18; i++)
        note(letter(c, i));
    finish_tree(p);
}
