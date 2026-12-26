#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), h = edit(p, 1, L"あいう", 0);
    U query[] = {GetLineCount, LineLength, GetHandle,   GetThumb,     LineIndex, LineFrom,
                 FmtLines,     LineScroll, ScrollCaret, FirstVisible, 0x31,      0x87};
    // WM_GETFONT and EM_GETHANDLE can return opaque handles.
    for (U i = 0; i < COUNT(query); i++) {
        U m = query[i];
        note(m);
        note(!!msg(h, m, 0));
        note(!!msg(h, m, 1));
        note(!!msg(h, m, -1));
    }
    choose(h, 1, 2);
    U start = 123, end = 456;
    note(SendMessageW(h, GetSel, (Word)&start, 0));
    note(start);
    note(SendMessageW(h, GetSel, 0, (Word)&end));
    note(end);
    note(SendMessageW(h, GetSel, (Word)&start, (Word)&start));
    note(start);
    snap(h);
    finish_tree(p);
}
