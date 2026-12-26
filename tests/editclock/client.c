#include "../editclip/api.h"
void start(void) {
    H p = blank(basic), a = edit(p, 1, L"日本", 0), b = edit(p, 2, L"いろ", 0);
    put(b);
    choose(a, 0, 1);
    CHECK(OpenClipboard(p), 8);
    note(msg(a, Copy, 0));
    snap(a);
    note(msg(a, Cut, 0));
    snap(a);
    note(msg(a, Paste, 0));
    snap(a);
    note(!!CloseClipboard());
    choose(b, 1, 1);
    note(msg(b, Paste, 0));
    snap(b);
    finish(p);
}
