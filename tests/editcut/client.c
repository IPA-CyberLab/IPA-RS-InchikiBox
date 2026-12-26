#include "../editclip/api.h"
void start(void) {
    H p = blank(basic), a = edit(p, 2, L"ABCあいう", 0), b = edit(p, 3, L"123", 0);
    choose(a, 1, 5);
    note(msg(a, Cut, 0));
    letters(a);
    inner(a);
    note(msg(b, Paste, 0));
    letters(b);
    inner(b);
    note(msg(a, Redo, 0));
    snap(a);
    note(msg(a, Clear, 0));
    snap(a);
    choose(a, 0, 2);
    msg(a, Paste, 0);
    letters(a);
    inner(a);
    note(msg(a, Redo, 0));
    snap(a);
    note(msg(a, Redo, 0));
    snap(a);
    choose(b, 0, ~0u);
    note(msg(b, Cut, 0));
    snap(b);
    note(msg(b, Paste, 0));
    snap(b);
    finish(p);
}
