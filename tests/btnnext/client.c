#include "../btnclass/api.h"
static void scan(H p, H h) {
    OBS(number(GetNextDlgTabItem(p, h, 0)));
    OBS(number(GetNextDlgTabItem(p, h, 1)));
    OBS(number(GetNextDlgGroupItem(p, h, 0)));
    OBS(number(GetNextDlgGroupItem(p, h, 1)));
}
void start(void) {
    H p = open_view(basic);
    scan(p, 0);
    scan(p, p);
    H a = button(p, 10, 0), b = button(p, 11, Disable | Visible);
    scan(p, 0);
    scan(p, a);
    scan(p, b);
    H c = button(p, 12, Visible), d = button(p, 13, Visible);
    scan(p, 0);
    scan(p, a);
    scan(p, c);
    scan(p, d);
    scan(p, p);
    finish_tree(p);
}
