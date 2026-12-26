#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"日本abc", 0);
    U keys[] = {39, 39, 37, 36, 35, 40, 38, 37, 8, 46, 39, 37, 13, 9, 27};
    for (U i = 0; i < COUNT(keys); i++) {
        note(msg(h, 256, keys[i]));
        note(sel(h));
        note(GetWindowTextLengthW(h));
    }
    type(h, L"\t\r\n");
    letters(h);
    inner(h);
    choose(h, 1, 3);
    msg(h, 256, 37);
    note(sel(h));
    choose(h, 1, 3);
    msg(h, 256, 39);
    note(sel(h));
    choose(h, 3, 1);
    msg(h, 256, 39);
    note(sel(h));
    note(msg(h, 258, 1));
    note(sel(h));
    type(h, L"\b");
    snap(h);
    finish_tree(p);
}
