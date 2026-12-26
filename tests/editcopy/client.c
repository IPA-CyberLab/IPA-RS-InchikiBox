#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"日本ABC", 0);
    U spaces[] = {0, 1, 4, 5, 6, 8};
    for (unsigned i = 0; i < COUNT(spaces); i++) {
        W b[10];
        for (int j = 0; j < 10; j++)
            b[j] = 999;
        b[0] = (W)spaces[i];
        note(SendMessageW(h, GetLine, i, (Word)b));
        for (int j = 0; j < 7; j++)
            note(b[j]);
    }
    for (unsigned i = 0; i < COUNT(spaces); i++) {
        W b[10];
        for (int j = 0; j < 10; j++)
            b[j] = 999;
        note(SendMessageW(h, 13, spaces[i], (Word)b));
        for (int j = 0; j < 6; j++)
            note(b[j]);
    }
    finish_tree(p);
}
