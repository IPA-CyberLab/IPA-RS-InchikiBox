#include "../editclip/api.h"
static Word proc(H p, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        note(sel((H)l));
        note(content((H)l));
        note(!!IsClipboardFormatAvailable(13));
        return 0;
    }
    return basic(p, m, w, l);
}
void start(void) {
    H p = blank(proc), a = edit(p, 1, L"Aあ2", 0), b = edit(p, 2, L"b", 0);
    choose(a, 1, 3);
    note(1);
    note(msg(a, Cut, 0));
    note(2);
    note(msg(b, Paste, 0));
    note(3);
    note(msg(b, Paste, 0));
    note(4);
    choose(b, 0, ~0u);
    note(msg(b, Copy, 0));
    note(5);
    note(msg(b, Clear, 0));
    note(6);
    note(msg(b, Undo, 0));
    note(7);
    note(msg(a, Paste, 0));
    finish(p);
}
