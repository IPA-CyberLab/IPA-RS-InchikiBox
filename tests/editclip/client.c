#include "api.h"
void start(void) {
    H p = blank(basic), a = edit(p, 1, L"ABCDE日本語", 0), b = edit(p, 2, L"123", 0);
    choose(a, 2, 7);
    note(msg(a, Copy, 0));
    note(!!IsClipboardFormatAvailable(13));
    snap(a);
    choose(b, 1, 2);
    note(msg(b, Paste, 0));
    letters(b);
    inner(b);
    note(msg(b, Undo, 0));
    snap(b);
    choose(a, 2, 2);
    note(msg(a, Copy, 0));
    note(!!IsClipboardFormatAvailable(13));
    note(msg(b, Paste, 0));
    letters(b);
    inner(b);
    empty(p);
    choose(b, 0, 2);
    note(msg(b, Paste, 0));
    snap(b);
    note(msg(a, Cut, 0));
    note(!!IsClipboardFormatAvailable(13));
    snap(a);
    finish(p);
}
