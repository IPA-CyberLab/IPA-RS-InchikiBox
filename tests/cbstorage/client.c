#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    U numbers[] = {0, 1, 0, 2, 12, 0, 16, 18, 23, 20};
    for (U i = 0; i < COUNT(numbers); i++) {
        OBS(send(c, InitStorage, numbers[i], 32));
        note(msg(c, GetCount, 0));
        note(append(c, L"ねこ"));
    }
    note(msg(c, Reset, 0));
    note(send(c, InitStorage, 0, 0));
    finish_tree(p);
}
