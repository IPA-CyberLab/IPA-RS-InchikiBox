#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    W out[32];
    for (U i = 0; i < 2; i++) {
        H c = list(p, 10 + i, FreeHeight | (i ? Extended : 0));
        seed(c, 3);
        int keys[] = {-2, -1, 0, 2, 3, 4};
        for (U j = 0; j < COUNT(keys); j++) {
            out[0] = 1234;
            OBS(send(c, GetText, keys[j], (Word)out));
            note(out[0]);
            OBS(msg(c, GetLength, keys[j]));
            OBS(msg(c, GetSel, keys[j]));
        }
    }
    finish_tree(p);
}
