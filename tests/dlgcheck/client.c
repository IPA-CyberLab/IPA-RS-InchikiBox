#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == SetCheck || m == GetCheck) {
        note(m);
        note(w);
        note(l);
        SetLastError(77);
        return 0x1234;
    }
    return basic(h, m, w, l);
}
void start(void) {
    H p = open_view(proc);
    H f = item(p, 10);
    note(number(f));
    button(p, 11, 3);
    button(p, 12, 6);
    button(p, 13, 0);
    for (int i = 10; i < 15; i++) {
        OBS(CheckDlgButton(p, i, 2));
        OBS(IsDlgButtonChecked(p, i));
        OBS(CheckDlgButton(p, i, 1));
        OBS(IsDlgButtonChecked(p, i));
        OBS(SendDlgItemMessageW(p, i, GetCheck, 0, 0));
    }
    OBS(CheckRadioButton(p, 10, 14, 11));
    OBS(CheckDlgButton(p, 10, 0x10003));
    finish_tree(p);
}
