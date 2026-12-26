#include "../editmeta/api.h"
void start(void) {
    H p = open_view(basic), c = edit(p, 10, 0, 0);
    snap(c);
    OBS(SetWindowTextW(c, L"仮名abc"));
    snap(c);
    OBS(choose(c, 1, 3));
    snap(c);
    OBS(replace(c, 1, L"日"));
    snap(c);
    OBS(SetDlgItemTextW(p, 10, L"同じ"));
    snap(c);
    OBS(SetWindowTextW(c, L"同じ"));
    snap(c);
    OBS(msg(c, 12, 0));
    snap(c);
    OBS(SetDlgItemInt(p, 10, -12, 1));
    snap(c);
    int ok;
    OBS(GetDlgItemInt(p, 10, &ok, 1));
    note(ok);
    finish_tree(p);
}
