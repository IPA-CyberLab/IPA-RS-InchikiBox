#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U count[] = {0, 1, 2, 3, 4, 5, 8, 15, 16, 23, 32, 129};
    for (U i = 0; i < COUNT(count); i++) {
        H c = list(p, 10 + i, FreeHeight);
        note(send(c, InitStorage, count[i], 64));
        note(send(c, InitStorage, count[i], 64));
        note(append(c, L"玉露"));
        note(send(c, InitStorage, count[i], 256));
        note(send(c, InitStorage, 0, 0));
        note(msg(c, GetCount, 0));
        note(msg(c, Reset, 0));
    }
    finish_tree(p);
}
