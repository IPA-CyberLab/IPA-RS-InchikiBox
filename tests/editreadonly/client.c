#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"abc", EditRead);
    note(style(h));
    choose(h, 0, -1);
    type(h, L"日");
    snap(h);
    note(msg(h, 0x303, 0));
    snap(h);
    note(replace(h, 1, L"上書き"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    note(!!SetWindowTextW(h, L"A"));
    snap(h);
    note(msg(h, ReadOnly, 0));
    note(style(h));
    note(replace(h, 1, L"b"));
    snap(h);
    note(msg(h, ReadOnly, 1));
    note(style(h));
    note(msg(h, Undo, 0));
    snap(h);
    note(msg(h, ReadOnly, 1));
    note(msg(h, ReadOnly, 0));
    note(style(h));
    type(h, L"z");
    snap(h);
    EnableWindow(h, 0);
    type(h, L"x");
    snap(h);
    note(replace(h, 1, L"y"));
    snap(h);
    finish_tree(p);
}
