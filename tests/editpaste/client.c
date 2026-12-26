#include "../editclip/api.h"
void start(void) {
    H p = blank(basic), a = edit(p, 1, L"", 0), b = edit(p, 2, L"", 0);
    const W *s[] = {L"a\nB", L"b\rc",  L"c\r\nd",    L"d\tE", L"\nX",
                    L"\rY",  L"\r\nZ", L"AB\r\r\nC", L"A\bB", L"あ①㍻"};
    for (U i = 0; i < COUNT(s); i++) {
        SetWindowTextW(a, s[i]);
        put(a);
        SetWindowTextW(b, L"0");
        choose(b, 0, ~0u);
        note(msg(b, Paste, 0));
        snap(b);
    }
    finish(p);
}
