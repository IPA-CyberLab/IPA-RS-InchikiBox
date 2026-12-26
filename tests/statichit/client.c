#include "../btnclass/api.h"
void start(void) {
    H p = open_view(basic);
    U styles[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 11, 12, 0x100, 0x200};
    for (U i = 0; i < COUNT(styles); i++) {
        H c = ctrl(p, 10 + i, L"Static", L"表示", styles[i] | Visible);
        note(SendMessageW(c, 0x84, 0, 0));
        note(SendMessageW(c, 0x84, 0, 0xffa6ff74));
        note(!!EnableWindow(c, 0));
        note(SendMessageW(c, 0x84, 0, 0xffa6ff74));
        note(!!EnableWindow(c, 1));
        note(number(SetFocus(c)));
        note(number(GetFocus()));
    }
    finish_tree(p);
}
