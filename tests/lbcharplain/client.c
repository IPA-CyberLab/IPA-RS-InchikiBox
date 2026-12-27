// A string-backed list processes WM_CHAR itself. WM_CHARTOITEM is for
// owner-drawn items without strings.
#include "../lbmeta/api.h"
static U chars;
static Word parent(H h, U m, Word w, Word l) {
    if (m == 0x2f) {
        chars++;
        return -2;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(parent), c = list(p, 10, 0x400 | FreeHeight | LsNotify);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    W inputs[] = {'d', 'a', 'd', 'f', 'G', 'g', 'i', 0x30ab};
    for (U i = 0; i < COUNT(inputs); i++) {
        note(msg(c, Char, inputs[i]));
        note(chars);
        snapshot(c);
    }
    finish_tree(p);
}
