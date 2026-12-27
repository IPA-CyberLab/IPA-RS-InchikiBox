#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight | Visible);
    const W *names[] = {L"松", L"桃", L"桜", L"梨", L"AB", L"小", L"Ab", L"栗", L"az"};
    for (U i = 0; i < COUNT(names); i++)
        append(c, names[i]);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    W keys[] = {'a', 'a', 'A', 'a', 'a', 'A', 'z', 'b', 0x6843, 0x68a8, 0x672a, 0x677e, 32, 8, 13};
    for (U i = 0; i < COUNT(keys); i++) {
        note(msg(c, Char, keys[i]));
        note(msg(c, GetCur, 0));
        note(msg(c, GetCaret, 0));
        note(msg(c, GetTop, 0));
        note(msg(c, GetAnchor, 0));
    }
    finish_tree(p);
}
