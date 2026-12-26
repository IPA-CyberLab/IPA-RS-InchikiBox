#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 1, L"ab", 0);
    U keys[] = {1, 2, 4, 5, 6, 7, 8, 9, 10, 13, 20, 25, 26, 27, 28, 30, 31, 32, 127};
    for (U i = 0; i < COUNT(keys); i++) {
        note(msg(h, 258, keys[i]));
        note(sel(h));
        note(GetWindowTextLengthW(h));
        note(content(h));
    }
    letters(h);
    finish_tree(p);
}
