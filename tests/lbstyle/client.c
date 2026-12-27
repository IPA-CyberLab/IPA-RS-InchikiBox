#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U styles[] = {0,
                  LsNotify,
                  LsSort,
                  Multi,
                  Strings,
                  FreeHeight,
                  Extended,
                  NoSel,
                  Visible | Tab | LsNotify,
                  Multi | Extended,
                  Disable | LsNotify,
                  NoSel | LsNotify,
                  4};
    for (U i = 0; i < COUNT(styles); i++) {
        H c = list(p, 10 + i, styles[i]);
        note(style(c));
        note(GetWindowLongW(c, -20));
        note(msg(c, DlgCode, 0));
        note(msg(c, GetCur, 0));
        note(msg(c, GetAnchor, 0));
        note(msg(c, GetCaret, 0));
        note(msg(c, GetSelCount, 0));
    }
    finish_tree(p);
}
