#include "../editclip/api.h"
void start(void) {
    H p = blank(basic), a = edit(p, 1, L"abcd", Password), b = edit(p, 2, L"いろ", 0);
    choose(a, 1, 3);
    note(msg(a, Copy, 0));
    note(!!IsClipboardFormatAvailable(13));
    snap(a);
    note(msg(a, Cut, 0));
    note(!!IsClipboardFormatAvailable(13));
    snap(a);
    put(b);
    note(msg(a, Paste, 0));
    snap(a);
    choose(a, 0, ~0u);
    note(msg(a, 258, 3));
    snap(a);
    note(msg(a, 258, 24));
    snap(a);
    note(msg(b, Paste, 0));
    snap(b);
    note(msg(a, Clear, 0));
    snap(a);
    finish(p);
}
