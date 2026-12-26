#include "../editmeta/api.h"
static U action, depth;
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w >> 16);
        note(GetWindowTextLengthW((H)l));
        if (!depth++ && (w >> 16) == 0x400) {
            if (action == 1)
                choose((H)l, 0, -1);
            if (action == 2)
                SetWindowTextW((H)l, L"再入");
            if (action == 3)
                note(!!DestroyWindow((H)l));
        }
        depth--;
        return 0;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc), h = edit(p, 10, L"abc", 0);
    for (action = 1; action <= 3; action++) {
        note(action);
        note(!!SetWindowTextW(h, L"あいうえ"));
        note(!!IsWindow(h));
        if (IsWindow(h))
            snap(h);
    }
    finish_tree(p);
}
