#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    append(c, L"ABC");
    append(c, L"ab");
    append(c, L"Abc");
    append(c, L"");
    append(c, L"猫");
    append(c, L"猫カフェ");
    const W *s[] = {L"ab",   L"aB", L"abc", L"",  L"ABCD", L"猫",
                    L"猫カ", L"Ab", L"c",   L"a", L"abc",  L"ab"};
    U at[] = {-1, 0, 1, 2, 2, 4, 5, 5, 6, 7, -2, -1};
    for (U i = 0; i < COUNT(at); i++) {
        note(search(c, FindString, at[i], s[i]));
        note(search(c, FindExact, at[i], s[i]));
        note(search(c, SelectString, at[i], s[i]));
        note(msg(c, GetCur, 0));
        note(msg(c, GetTop, 0));
    }
    finish_tree(p);
}
