#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, 0);
    W title[] = {0x65e5, 0xd83c, 0xdf75, 0x672c, 0};
    note(append(c, title));
    title[0] = 'A';
    note(append(c, title));
    note(append(c, L"ｶﾞ"));
    note(append(c, L""));
    note(append(c, L"A\tB"));
    note(append(c, L"あ\r\nい"));
    note(append(c, L"金&銀"));
    for (U i = 0; i < 8; ++i)
        string(c, i);
    note(GetWindowTextLengthW(c));
    note(msg(c, SetCur, 3));
    note(GetWindowTextLengthW(c));
    finish_tree(p);
}
