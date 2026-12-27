#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(commands), c = combo(p, 10, Visible);
    seed(c, 9);
    focus_combo(p, c);
    note(msg(c, SetCur, 3));
    int v[] = {-120, 120, 60, 60, -30, -240, 0};
    for (U i = 0; i < COUNT(v); i++) {
        note(100 + i);
        note(send(c, 0x20a, (U)v[i] << 16, 0));
        note(msg(c, GetCur, 0));
    }
    note(108);
    SetFocus(0);
    finish_tree(p);
}
