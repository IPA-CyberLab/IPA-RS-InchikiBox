#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i < 2; i++) {
        H c = list(p, 10 + i, i ? Multi : 0);
        snapshot(c);
        both(SendMessageW(c, GetCur, 0, 0));
        both(SendMessageW(c, GetSel, 0, 0));
        both(SendMessageW(c, GetLength, 0, 0));
        both(SendMessageW(c, GetData, 0, 0));
        note(msg(c, GetSelCount, 0));
        note(msg(c, SetAnchor, 0));
        note(msg(c, SetAnchor, -1));
        note(msg(c, SetCaret, 0));
        note(msg(c, SetCaret, -1));
        note(msg(c, SetCur, 0));
        note(msg(c, SetCur, -1));
        note(msg(c, SetTop, 0));
        note(msg(c, SetTop, 1));
        note(msg(c, SetTop, -1));
        note(send(c, SetSel, 1, -1));
        note(search(c, FindString, -1, L"a"));
        note(search(c, FindExact, -1, L""));
        note(search(c, SelectString, -1, L"a"));
        note(msg(c, SetCount, 3));
        note(msg(c, GetCount, 0));
        note(msg(c, Reset, 0));
        snapshot(c);
        note(send(c, FromPoint, 0, code(8, 5)));
        indices(c, 4);
    }
    finish_tree(p);
}
