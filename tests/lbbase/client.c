#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    snapshot(c);
    note(append(c, L"あ"));
    snapshot(c);
    note(append(c, L"いうえ"));
    snapshot(c);
    note(append(c, L""));
    note(append(c, L"あ"));
    snapshot(c);
    note(msg(c, SetCur, 1));
    snapshot(c);
    for (U i = 0; i < 5; i++)
        string(c, i);
    note(msg(c, GetSel, 1));
    note(msg(c, GetSel, 0));
    note(msg(c, GetSel, 4));
    note(msg(c, SetCur, -1));
    snapshot(c);
    note(msg(c, Reset, 0));
    snapshot(c);
    finish_tree(p);
}
