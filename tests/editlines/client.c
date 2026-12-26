#include "../editmeta/api.h"
static void report(H h) {
    note(GetWindowTextLengthW(h));
    note(msg(h, GetLineCount, 0));
    note(msg(h, FirstVisible, 0));
    U at[] = {0, 1, 5, 9, -1, -2};
    for (U i = 0; i < COUNT(at); i++) {
        note(msg(h, LineIndex, at[i]));
        note(msg(h, LineFrom, at[i]));
        note(msg(h, LineLength, at[i]));
    }
}
void start(void) {
    H p = open_view(basic), h = edit(p, 10, L"", 0);
    report(h);
    CHECK(SetWindowTextW(h, L"ab\r\ncd\nef"), 6);
    report(h);
    letters(h);
    choose(h, 1, 6);
    report(h);
    note(msg(h, ScrollCaret, 0));
    note(msg(h, FmtLines, 1));
    note(msg(h, GetThumb, 0));
    finish_tree(p);
}
