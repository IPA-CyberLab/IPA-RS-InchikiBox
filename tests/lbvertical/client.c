#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 20);
    send(c, SetHeight, 0, 20);
    msg(c, SetCur, 4);
    msg(c, SetTop, 5);
    U input[] = {1, 0, 2, 3, code(4, 8), code(5, 9), 6, 7, 8, 0, 3, 2, code(4, 50), code(5, 2)};
    for (U i = 0; i < COUNT(input); i++) {
        note(msg(c, 0x115, input[i]));
        note(msg(c, GetTop, 0));
        note(msg(c, GetCur, 0));
        note(msg(c, GetCaret, 0));
    }
    finish_tree(p);
}
