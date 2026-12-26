#include "../btnclass/api.h"
static void change(H p, int first, int last, int set) {
    OBS(CheckRadioButton(p, first, last, set));
    for (int i = 10; i < 16; i++) {
        H h = GetDlgItem(p, i);
        note(h ? pressed(h) : 8);
    }
}
void start(void) {
    H p = open_view(basic);
    button(p, 15, 9 | Group | Visible);
    button(p, 12, 9 | Visible);
    button(p, 14, 4 | Group);
    button(p, 11, 3);
    button(p, 10, 9);
    change(p, 10, 15, 12);
    change(p, 10, 15, 14);
    change(p, 10, 15, 11);
    change(p, 11, 14, 13);
    change(p, 10, 15, 16);
    change(p, 12, 15, 15);
    change(p, 10, 12, 10);
    change(p, 15, 10, 11);
    change(p, 30, 32, 31);
    change(p, 10, 10, 10);
    finish_tree(p);
}
