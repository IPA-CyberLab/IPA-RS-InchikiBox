#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"ABC", 0);
    choose(h, 1, 1);
    type(h, L"1");
    snap(h);
    type(h, L"23");
    snap(h);
    msg(h, Undo, 0);
    snap(h);
    msg(h, Undo, 0);
    snap(h);
    choose(h, 4, 4);
    type(h, L"\b\b");
    snap(h);
    msg(h, Undo, 0);
    snap(h);
    choose(h, 1, 1);
    msg(h, 0x100, 46);
    msg(h, 0x100, 46);
    snap(h);
    msg(h, Undo, 0);
    snap(h);
    choose(h, 0, 0);
    replace(h, 1, L"12");
    replace(h, 1, L"34");
    snap(h);
    msg(h, Undo, 0);
    snap(h);
    choose(h, 0, 0);
    msg(h, 0x102, 'a');
    choose(h, 1, 1);
    msg(h, 0x102, 'b');
    snap(h);
    msg(h, Undo, 0);
    snap(h);
    finish_tree(p);
}
