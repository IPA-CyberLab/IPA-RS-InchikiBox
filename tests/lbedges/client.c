#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 3);
    send(c, SetHeight, 0, 20);
    for (U i = 0; i < 6; i++) {
        int index = (int)i - 3;
        Rect r = {10, 11, 12, 13};
        note(send(c, GetRect, index, (Word)&r));
        bounds(&r);
        note(msg(c, GetLength, index));
        note(msg(c, GetSel, index));
    }
    W tmp[20] = {65, 66, 67, 68};
    note(send(c, GetText, -1, (Word)tmp));
    note(tmp[0]);
    note(search(c, InsertString, -3, L"後"));
    snapshot(c);
    note(search(c, InsertString, -4, L"前"));
    snapshot(c);
    note(search(c, FindString, 0x10001, L"b"));
    note(search(c, FindString, 0x10001, L"a"));
    note(msg(c, SetCur, 0x10001));
    snapshot(c);
    note(msg(c, SetTop, 0x10001));
    snapshot(c);
    finish_tree(p);
}
