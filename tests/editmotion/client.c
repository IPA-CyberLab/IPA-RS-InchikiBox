#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 1, L"", 0);
    const W *s[] = {L"か\u3099き", L"e\u0301x", L"\u2764\ufe0fx", L"a😀x", L"a\r\nx", L"🇯🇵x"};
    for (U i = 0; i < COUNT(s); i++) {
        CHECK(SetWindowTextW(h, s[i]), 4);
        U n = GetWindowTextLengthW(h);
        note(n);
        for (U j = 0; j < n; j++) {
            choose(h, j, j);
            msg(h, 256, 39);
            note(sel(h) >> 16);
            msg(h, 256, 37);
            note(sel(h) >> 16);
        }
        choose(h, n - 1, n - 1);
        type(h, L"\b");
        note(content(h));
        note(sel(h));
        msg(h, Undo, 0);
        note(sel(h));
        note(content(h));
    }
    finish_tree(p);
}
