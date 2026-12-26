#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"文字", 0);
    U limits[] = {0, 1, 2, 3, 0, 0xffff, 0x10000, 0x80000000, ~0u, 0x7fffffff, 100000, 0};
    for (unsigned i = 0; i < COUNT(limits); i++) {
        OBS(msg(h, Limit, limits[i]));
        note(msg(h, GetLimit, 0));
        note(GetWindowTextLengthW(h));
    }
    note(msg(h, SetModify, 1));
    note(msg(h, GetModify, 0));
    note(msg(h, SetModify, 0));
    note(msg(h, GetModify, 0));
    note(msg(h, SetModify, 2));
    note(msg(h, GetModify, 0));
    note(msg(h, SetModify, 0x10000));
    note(msg(h, GetModify, 0));
    finish_tree(p);
}
