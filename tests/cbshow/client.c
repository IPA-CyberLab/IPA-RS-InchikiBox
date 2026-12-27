#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(commands), c = combo(p, 10, Visible);
    seed(c, 5);
    note(msg(c, SetCur, 1));
    ShowWindow(p, 8);
    U v[] = {0, 1, 1, 0, 0, 1, 0};
    for (U i = 0; i < COUNT(v); i++) {
        note(100 + i);
        note(msg(c, ShowDrop, v[i]));
        note(msg(c, Dropped, 0));
        note(GetFocus() == c);
        note(GetCapture() == c);
    }
    note(108);
    SetFocus(0);
    finish_tree(p);
}
