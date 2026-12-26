#include "../editmeta/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w >> 16);
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), h = edit(p, 10, L"ab", 0);
    note(msg(h, Limit, 4));
    snap(h);
    choose(h, 2, 2);
    note(replace(h, 1, L"日本語"));
    snap(h);
    type(h, L"x");
    snap(h);
    choose(h, 1, 3);
    note(replace(h, 1, L"ABCD"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    note(!!SetWindowTextW(h, L"長い文字列"));
    snap(h);
    choose(h, 2, 2);
    type(h, L"B");
    snap(h);
    choose(h, 0, 2);
    note(replace(h, 0, L"C"));
    snap(h);
    finish_tree(p);
}
