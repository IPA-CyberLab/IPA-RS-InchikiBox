#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, CbSort);
    const W *s[] = {L"z", L"n", L"a", L"m", L"y", L"n", L"n", L"A", L"N"};
    for (U i = 0; i < COUNT(s); i++) {
        U index = append(c, s[i]);
        note(index);
        note(send(c, SetData, index, i + 1));
    }
    note(search(c, InsertString, 0, L"q"));
    note(search(c, InsertString, -1, L"b"));
    for (U i = 0; i < msg(c, GetCount, 0) && i < 20; i++) {
        note(letter(c, i));
        note(msg(c, GetData, i));
    }
    finish_tree(p);
}
