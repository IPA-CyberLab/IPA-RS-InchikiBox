#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"日本", 0);
    inner(h);
    note(msg(h, SetModify, 1));
    inner(h);
    choose(h, 0, -1);
    inner(h);
    note(replace(h, 1, L"日本"));
    snap(h);
    note(msg(h, SetModify, 0));
    inner(h);
    note(msg(h, ClearUndo, 0));
    inner(h);
    note(msg(h, Undo, 0));
    snap(h);
    note(replace(h, 0, L"語"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    note(!!SetWindowTextW(h, L""));
    snap(h);
    note(replace(h, 1, L""));
    snap(h);
    note(replace(h, 0, L""));
    snap(h);
    note(msg(h, 0x303, 0));
    snap(h);
    finish_tree(p);
}
