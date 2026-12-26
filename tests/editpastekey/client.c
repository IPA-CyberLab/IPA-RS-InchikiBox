#include "../editclip/api.h"
void start(void) {
    H p = blank(basic), a = edit(p, 1, L"abcd", 0), b = edit(p, 2, L"いろ", 0);
    choose(a, 1, 3);
    note(msg(a, 258, 3));
    snap(a);
    note(!!IsClipboardFormatAvailable(13));
    note(msg(b, 258, 22));
    snap(b);
    choose(b, 1, 4);
    note(msg(b, 258, 24));
    snap(b);
    note(msg(a, 258, 22));
    snap(a);
    note(msg(a, 258, 26));
    snap(a);
    note(msg(b, 258, 26));
    snap(b);
    choose(a, 0, 3);
    msg(a, ReadOnly, 1);
    note(msg(a, 258, 3));
    snap(a);
    note(msg(a, 258, 24));
    snap(a);
    note(msg(a, 258, 22));
    snap(a);
    choose(b, 0, ~0u);
    note(msg(b, 258, 22));
    snap(b);
    finish(p);
}
