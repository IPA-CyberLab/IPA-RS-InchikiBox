#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i < 3; ++i) {
        H c = list(p, 10 + i, FreeHeight);
        OBS(search(c, FindString, -1, L"B"));
        OBS(append(c, L"a"));
        OBS(append(c, L"b"));
        OBS(search(c, FindExact, -1, L"b"));
        OBS(search(c, FindString, -1, L"d"));
        OBS(search(c, FindExact, -1, L"a"));
        OBS(search(c, SelectString, -1, L"A"));
        OBS(search(c, SelectString, -1, L"c"));
        OBS(msg(c, Reset, 0));
        seed(c, 3);
        OBS(search(c, FindString, -1, L"C"));
        OBS(search(c, FindString, -1, L"z"));
        OBS(search(c, FindString, -1, L"Z"));
    }
    finish_tree(p);
}
