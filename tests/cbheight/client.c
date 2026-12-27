#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    seed(c, 6);
    U indexes[] = {0, 1, -1, -2, 6, 2, 0, 0, 0, 1, 0};
    U values[] = {20, 24, 16, 13, 19, 18, 256, 255, 0, 8, 17};
    for (U i = 0; i < COUNT(indexes); i++) {
        OBS(send(c, SetHeight, indexes[i], values[i]));
        note(msg(c, GetHeight, 0));
        note(msg(c, GetHeight, 1));
        note(msg(c, GetHeight, -1));
        note(msg(c, GetHeight, -2));
    }
    finish_tree(p);
}
