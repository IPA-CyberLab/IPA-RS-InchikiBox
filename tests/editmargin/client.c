#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), a = edit(p, 1, L"abc", 0);
    U flags[] = {3, 1, 2, 0, 4, 7, 1, 2, 3, 3, 3, 3};
    U values[] = {0x10002, 0x30004,  0x50006, 0x70008,    0x9000a, 0x20003,
                  40,      40 << 16, 0x20003, 0xeeee2222, 0,       0x10001};
    for (U i = 0; i < COUNT(values); i++) {
        note(SendMessageW(a, SetMargins, flags[i], values[i]));
        note(msg(a, GetMargins, 0));
        Rect r = {-55, -55, -55, -55};
        note(SendMessageW(a, GetRect, 0, (Word)&r));
        note(r.x);
        note(r.right);
    }
    finish_tree(p);
}
