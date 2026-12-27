#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U count[] = {0, 1, 2, 3, 31, 32, 33, 68, 120};
    for (U i = 0; i < COUNT(count); i++) {
        H c = list(p, 10 + i, FreeHeight);
        note(send(c, InitStorage, count[i], 0));
        for (U j = 0; j < 129; j++) {
            CHECK(append(c, L"文書") == j, 5);
            if (j == 0 || j == 1 || j == 2 || j == 31 || j == 32 || j == 33 || j == 64 ||
                j == 100 || j == 128)
                note(send(c, InitStorage, 0, 0));
        }
    }
    finish_tree(p);
}
