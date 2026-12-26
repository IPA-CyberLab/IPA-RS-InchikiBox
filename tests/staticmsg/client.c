#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    U styles[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 11, 12, 0x100, 0x200};
    for (U i = 0; i < COUNT(styles); i++) {
        H c = ctrl(p, 10 + i, L"static", L"文字", styles[i]);
        note(style(c));
        note(GetWindowLongW(c, -20));
        note(msg(c, DlgCode, 0));
        note(msg(c, 0x31, 0) == 0);
        note(msg(c, 0x171, 0) == 0);
        note(msg(c, 0x173, 0) == 0);
    }
    finish_tree(p);
}
