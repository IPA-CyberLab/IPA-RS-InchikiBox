#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"ABC", 0);
    note(msg(h, Undo, 0));
    snap(h);
    choose(h, 1, 2);
    note(replace(h, 1, L"ほげ"));
    snap(h);
    for (unsigned i = 0; i < 3; i++) {
        note(msg(h, Undo, 0));
        snap(h);
    }
    choose(h, 0, -1);
    note(msg(h, 0x303, 0));
    snap(h);
    note(msg(h, 0x304, 0));
    snap(h);
    type(h, L"xy");
    snap(h);
    note(msg(h, 0x304, 0));
    snap(h);
    note(msg(h, 0x304, 0));
    snap(h);
    note(replace(h, 0, L"猫"));
    snap(h);
    note(msg(h, Undo, 0));
    snap(h);
    msg(h, ClearUndo, 0);
    snap(h);
    finish_tree(p);
}
