#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == GetCheck || m == SetCheck) {
        note(number(h));
        note(w);
        return 0;
    }
    return basic(h, m, w, l);
}
static void trace(H p) {
    for (U i = 10; i < 14; i++) {
        H h = GetDlgItem(p, i);
        note(pack(GetNextDlgTabItem(p, h, 0), GetNextDlgTabItem(p, h, 1),
                  GetNextDlgGroupItem(p, h, 0), GetNextDlgGroupItem(p, h, 1)));
    }
}
void start(void) {
    H p = open_view(proc), a = add(p, 10, L"A", 1, 1, 12, 12, Visible | Tab, 0);
    H b = add(p, 11, L"B", 2, 2, 14, 13, Group | Visible | Tab, 0);
    H c = add(p, 12, L"C", 3, 3, 16, 14, Group | Visible, 0);
    item(c, 15);
    add(p, 13, L"D", 4, 4, 18, 15, Visible, 0);
    trace(p);
    ShowWindow(b, 0);
    trace(p);
    ShowWindow(c, 0);
    trace(p);
    ShowWindow(a, 0);
    trace(p);
    OBS(CheckRadioButton(p, 10, 15, 15));
    OBS(CheckRadioButton(c, 15, 15, 15));
    OBS(CheckRadioButton(a, 0, 2, 1));
    OBS(CheckRadioButton(p, 99, 1, 10));
    finish_tree(p);
}
