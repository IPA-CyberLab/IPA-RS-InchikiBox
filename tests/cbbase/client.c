#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    snapshot(c);
    label(c);
    note(append(c, L"りんご"));
    note(append(c, L"みかん"));
    note(append(c, L""));
    note(append(c, L"柿"));
    snapshot(c);
    label(c);
    U choices[] = {1, 1, 0, 2, 3, 4, 5, 7, -2, -1, 0, -1};
    for (U i = 0; i < COUNT(choices); i++) {
        note(msg(c, SetCur, choices[i]));
        note(msg(c, GetCur, 0));
        label(c);
    }
    finish_tree(p);
}
