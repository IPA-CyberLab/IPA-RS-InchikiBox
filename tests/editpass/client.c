#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i < 2; i++) {
        H h = edit(p, 10 + i, L"例AB", i ? Password : 0);
        note(style(h));
        note(msg(h, GetPassword, 0));
        letters(h);
        note(msg(h, SetPassword, '*'));
        note(style(h));
        note(msg(h, GetPassword, 0));
        letters(h);
        note(msg(h, SetPassword, 0x25cf));
        note(style(h));
        note(msg(h, GetPassword, 0));
        type(h, L"Z");
        letters(h);
        note(msg(h, SetPassword, 0));
        note(style(h));
        note(msg(h, GetPassword, 0));
        letters(h);
    }
    finish_tree(p);
}
