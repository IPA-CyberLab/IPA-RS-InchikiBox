#include "../editmeta/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(number((H)l));
        snap((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), h = edit(p, 10, L"abc", 0);
    note(1);
    SetWindowTextW(h, L"あいうえ");
    note(2);
    choose(h, 1, 2);
    note(3);
    replace(h, 1, L"kk");
    note(4);
    msg(h, Undo, 0);
    note(5);
    msg(h, SetModify, 0);
    note(6);
    type(h, L"A");
    note(7);
    msg(h, ClearUndo, 0);
    finish_tree(p);
}
