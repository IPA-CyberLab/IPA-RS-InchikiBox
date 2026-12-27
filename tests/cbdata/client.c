#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    seed(c, 4);
    U indexes[] = {0, 3, 4, 1, -1, 2, -2};
    for (U i = 0; i < COUNT(indexes); i++) {
        U index = indexes[i];
        OBS(msg(c, GetData, index));
        OBS(send(c, SetData, index, 0x1234567822345000ull + i));
        Word v = SendMessageW(c, GetData, index, 0);
        note(v);
        note(v >> 32);
    }
    note(msg(c, SetCur, 1));
    note(msg(c, DeleteString, 0));
    for (U i = 0; i < 4; i++) {
        note(letter(c, i));
        note(msg(c, GetData, i));
    }
    snapshot(c);
    finish_tree(p);
}
