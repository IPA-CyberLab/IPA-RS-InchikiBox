#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, Visible);
    append(c, L"abc");
    append(c, L"apple");
    append(c, L"bee");
    append(c, L"AX");
    append(c, L"魚");
    append(c, L"猫");
    focus_combo(p, c);
    U chars[] = {'b', 'e', 'a', 'a', 'x', 8, 27, 'A', 'a', 'a', 'W', L'猫', 9, 13, 32};
    for (U i = 0; i < COUNT(chars); i++) {
        note(msg(c, Char, chars[i]));
        note(msg(c, GetCur, 0));
        note(msg(c, Dropped, 0));
        label(c);
    }
    SetFocus(0);
    finish_tree(p);
}
