#include "../editmeta/api.h"
static U events;
static Word proc(H p, U m, Word w, Word l) {
    if (m == Command) {
        events = events * 129 + (w >> 16);
        return 0;
    }
    return basic(p, m, w, l);
}
void start(void) {
    H p = open_view(proc), h = edit(p, 1, L"123456", 0);
    for (U i = 1; i <= 6; i++) {
        msg(h, Limit, 3);
        SetWindowTextW(h, L"123456");
        choose(h, 0, i);
        events = 0;
        note(replace(h, 1, L"あい"));
        note(events);
        snap(h);
        note(msg(h, Undo, 0));
        snap(h);
    }
    finish_tree(p);
}
