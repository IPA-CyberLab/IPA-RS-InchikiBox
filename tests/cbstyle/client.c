#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U styles[] = {0,        CbSort,   CbStrings, FreeHeight,     Visible | Tab,
                  0x200000, 0x100000, 0x800000,  0x1000,         0x2000,
                  0x800,    0x40,     0x80,      Disable | Group};
    for (U i = 0; i < COUNT(styles); i++) {
        H c = combo(p, i + 10, styles[i]);
        note(style(c));
        note(GetWindowLongW(c, -20));
        note(GetDlgCtrlID(c));
        note(msg(c, DlgCode, 0));
        note(!GetWindow(c, 5));
        note(msg(c, GetWidth, 0));
    }
    finish_tree(p);
}
