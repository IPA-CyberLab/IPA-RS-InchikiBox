#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(commands), c = combo(p, 10, Visible);
    seed(c, 4);
    note(msg(c, SetCur, 0));
    ShowWindow(p, 8);
    U x[] = {5, 74};
    for (U i = 0; i < 2; i++) {
        note(100 + i);
        Word at = x[i] | (8 << 16);
        note(send(c, 0x201, 1, at));
        note(GetCapture() == c);
        note(msg(c, Dropped, 0));
        note(send(c, 0x202, 0, at));
        note(GetCapture() == c);
        note(msg(c, Dropped, 0));
        note(msg(c, ShowDrop, 0));
        note(GetCapture() == c);
    }
    SetFocus(0);
    finish_tree(p);
}
