#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    for (U i = 0; i < 4; i++) {
        if (i)
            seed(c, 4);
        if (i > 1)
            note(msg(c, SetCur, i));
        snapshot(c);
        label(c);
        note(msg(c, Reset, 0));
        snapshot(c);
        label(c);
    }
    note(append(c, L"橙"));
    note(msg(c, SetCur, 0));
    note(msg(c, GetData, 0));
    label(c);
    finish_tree(p);
}
