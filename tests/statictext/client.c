#include "../btnclass/api.h"
static void test(H p, U style) {
    H c = ctrl(p, 10, L"static", L"仮名 ABC", style);
    W s[32];
    note(GetWindowTextLengthW(c));
    note(GetWindowTextW(c, s, 32));
    note(equal(s, L"仮名 ABC"));
    note(!!SetWindowTextW(c, L"日本語"));
    note(msg(c, 14, 0));
    note(GetWindowTextW(c, s, 32));
    note(equal(s, L"日本語"));
    CHECK(DestroyWindow(c), 4);
}
void start(void) {
    H p = open_view(basic);
    U styles[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 11, 12, 0x100, 0x200};
    for (U i = 0; i < COUNT(styles); i++)
        test(p, styles[i]);
    finish_tree(p);
}
