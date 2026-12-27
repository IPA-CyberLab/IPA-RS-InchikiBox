#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    seed(c, 5);
    U indexes[] = {0, 2, 5, 6, 0, -2, -1, 1, -1, 4, 0x80000000u, 5};
    for (U i = 0; i < COUNT(indexes); i++) {
        OBS(msg(c, SetCur, indexes[i]));
        snapshot(c);
    }
    note(SendMessageW(c, SetCur, 0x1234567800000002ull, 0));
    snapshot(c);
    note((Word)SendMessageW(c, SetCur, -1, 0) >> 32);
    note((Word)SendMessageW(c, GetCur, 0, 0) >> 32);
    finish_tree(p);
}
