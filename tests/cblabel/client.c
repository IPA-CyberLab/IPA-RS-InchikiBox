#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    append(c, L"色見本");
    note(msg(c, SetCur, 0));
    for (U n = 0; n < 7; ++n) {
        W t[8];
        for (U j = 0; j < 8; j++)
            t[j] = 0x5555;
        note(send(c, 13, n, (Word)t));
        for (U j = 0; j < 5; j++)
            note(t[j]);
        note(GetWindowTextW(c, t, n));
        for (U j = 0; j < 5; j++)
            note(t[j]);
    }
    note(!!SetWindowTextW(c, L"青"));
    label(c);
    note(msg(c, GetCur, 0));
    finish_tree(p);
}
