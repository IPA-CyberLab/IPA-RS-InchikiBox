#include "../editmeta/api.h"
enum { Pos = 0xd6, At = 0xd7 };
static void inspect_at(H h) {
    SendMessageW(h, SetMargins, 3, 0x20003);
    U start = msg(h, Pos, 0);
    for (U i = 0; i < 5; i++) {
        U p = msg(h, Pos, i);
        note(p == ~0u);
        note((p & 65535) > (start & 65535));
        if (p != ~0u)
            note(SendMessageW(h, At, 0, p));
    }
    note(msg(h, Pos, ~0u) == ~0u);
    U coords[] = {0, 2, 3, 59, 60, 61, 0xffff, 0x130003, 0x140003, 0xffff0003};
    for (U i = 0; i < COUNT(coords); i++)
        note(SendMessageW(h, At, 0, coords[i]));
}
void start(void) {
    H p = open_view(basic);
    inspect_at(edit(p, 1, L"ABC", 0));
    inspect_at(edit(p, 2, L"12", Password));
    inspect_at(edit(p, 3, L"", 0));
    finish_tree(p);
}
