#include "../editmeta/api.h"
enum { SetWordBreak = 0xd0, GetWordBreak = 0xd1 };
static int breaking(W *text, int current, int size, int action) {
    (void)text;
    (void)size;
    (void)action;
    return current;
}
void start(void) {
    H p = open_view(basic), h = edit(p, 1, L"abc", 0), b = edit(p, 2, L"xyz", 0);
    Word orig = SendMessageW(h, GetWordBreak, 0, 0);
    note(!orig);
    for (U i = 0; i < 4; i++) {
        Word target = (i % 2 ? orig : (Word)breaking);
        note(SendMessageW(h, SetWordBreak, 0, target));
        note(SendMessageW(h, GetWordBreak, 0, 0) == target);
        note(SendMessageW(b, GetWordBreak, 0, 0) == orig);
        snap(h);
    }
    finish_tree(p);
}
