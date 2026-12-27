#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U count[] = {0, 1, 3, 17, 32, 63, 64, 128};
    for (U i = 0; i < COUNT(count); i++) {
        H c = list(p, 10 + i, FreeHeight);
        note(send(c, InitStorage, count[i], 0));
        note(send(c, InitStorage, 0, 0));
        note(append(c, L"林檎"));
        note(send(c, InitStorage, 0, 0));
        note(send(c, InitStorage, 1, 0));
        note(append(c, L"柿"));
        note(send(c, InitStorage, 0, 128));
        note(msg(c, DeleteString, 0));
        note(send(c, InitStorage, 0, 0));
        note(msg(c, Reset, 0));
        note(send(c, InitStorage, 0, 0));
    }
    finish_tree(p);
}
