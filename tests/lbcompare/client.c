#include "../lbmeta/api.h"
static void compare(H c) {
    const W *names[] = {L"桃", L"桃", L"A", L"c", L"c", L"z", L"z", L"桃", L"松", L"B"};
    for (U i = 0; i < COUNT(names); i++)
        OBS(search(c, FindString, -1, names[i]));
}
void start(void) {
    H p = open_view(basic);
    for (U i = 0; i < 3; ++i) {
        H c = list(p, 10 + i, FreeHeight);
        seed(c, 4);
        append(c, L"松");
        compare(c);
    }
    finish_tree(p);
}
