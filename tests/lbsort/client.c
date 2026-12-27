#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, LsSort | FreeHeight);
    send(c, SetHeight, 0, 20);
    const W *t[] = {L"Zulu", L"Cherry", L"apple",  L"banana", L"ap",
                    L"",     L"apple",  L"Cherry", L"CHERRY", L"cat"};
    for (U i = 0; i < COUNT(t); i++) {
        U at = append(c, t[i]);
        note(at);
        note(send(c, SetData, at, 100 + i));
        if (i == 1)
            note(msg(c, SetCur, at));
        note(msg(c, GetCur, 0));
    }
    for (U i = 0; i < COUNT(t); i++) {
        note(letter(c, i));
        note(msg(c, GetData, i));
    }
    note(search(c, InsertString, 0, L"Zebra"));
    note(letter(c, 0));
    snapshot(c);
    finish_tree(p);
}
