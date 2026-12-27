#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    Rect r;
    for (U i = 0; i < 2; i++) {
        if (i)
            seed(c, 6);
        int keys[] = {-2, -1, 0, 1, 3, 5, 6};
        for (U j = 0; j < COUNT(keys); j++) {
            r = (Rect){1, 2, 3, 4};
            OBS(send(c, GetRect, keys[j], (Word)&r));
            bounds(&r);
        }
    }
    finish_tree(p);
}
