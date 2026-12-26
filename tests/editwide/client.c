#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"A😀Bか\u3099", 0);
    letters(h);
    for (U i = 0; i < 7; i++) {
        choose(h, i, i);
        note(sel(h));
        msg(h, 256, 39);
        note(sel(h));
        msg(h, 256, 37);
        note(sel(h));
    }
    choose(h, 3, 3);
    type(h, L"\b");
    letters(h);
    inner(h);
    msg(h, Undo, 0);
    letters(h);
    inner(h);
    choose(h, 1, 1);
    msg(h, 256, 46);
    letters(h);
    inner(h);
    msg(h, Undo, 0);
    letters(h);
    inner(h);
    choose(h, 1, 2);
    note(sel(h));
    choose(h, 2, 3);
    note(sel(h));
    choose(h, 0, -1);
    type(h, L"春🌸");
    letters(h);
    inner(h);
    finish_tree(p);
}
