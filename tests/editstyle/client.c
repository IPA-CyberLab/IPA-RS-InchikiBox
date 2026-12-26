#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic);
    U styles[] = {0,        AutoH,    1,      2,     Lower,         Upper,
                  Password, EditRead, Number, 0x100, Visible | Tab, AutoH | 1,
                  AutoH | 2};
    for (U i = 0; i < COUNT(styles); i++) {
        H h = ctrl(p, 10 + i, L"Edit", L"aB日", styles[i]);
        note(style(h));
        note(GetWindowLongW(h, -20));
        note(msg(h, DlgCode, 0));
        note(content(h));
        note(msg(h, GetPassword, 0));
        note(msg(h, GetLimit, 0));
        note(sel(h));
    }
    finish_tree(p);
}
