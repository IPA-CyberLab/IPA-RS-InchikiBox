#include "../editclip/api.h"
void start(void) {
    H p = blank(basic), a = edit(p, 1, L"Abあ", EditRead), b = edit(p, 2, L"b", 0);
    put(b);
    choose(a, 0, 2);
    note(msg(a, Cut, 0));
    snap(a);
    note(msg(b, Paste, 0));
    snap(b);
    note(msg(a, Copy, 0));
    snap(a);
    note(msg(b, Paste, 0));
    snap(b);
    note(msg(a, Paste, 0));
    snap(a);
    note(msg(a, Clear, 0));
    snap(a);
    note(msg(a, ReadOnly, 0));
    choose(a, 0, ~0u);
    put(b);
    note(msg(a, Paste, 0));
    snap(a);
    note(msg(a, ReadOnly, 1));
    note(msg(a, Undo, 0));
    snap(a);
    note(msg(a, Redo, 0));
    snap(a);
    finish(p);
}
