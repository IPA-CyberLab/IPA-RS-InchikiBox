#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"abc", 0);
    choose(h, 1, 2);
    note(replace(h, 1, L"日"));
    snap(h);
    note(replace(h, 1, L"本"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    note(replace(h, 1, L"abc"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    choose(h, 0, -1);
    note(replace(h, 1, L""));
    snap(h);
    note(replace(h, 1, L"かな"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    choose(h, 0, 0);
    type(h, L"a");
    note(replace(h, 0, L"XY"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    choose(h, 0, 2);
    note(replace(h, 1, L"q\r\nr"));
    letters(h);
    inner(h);
    finish_tree(p);
}
