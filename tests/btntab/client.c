#include "../btnclass/api.h"
static void scan(H p, H h) {
    note(pack(GetNextDlgTabItem(p, h, 0), GetNextDlgTabItem(p, h, 1), GetNextDlgGroupItem(p, h, 0),
              GetNextDlgGroupItem(p, h, 1)));
}
void start(void) {
    H p = open_view(basic), items[10] = {0};
    scan(p, 0);
    U flags[] = {Visible,     Visible | Tab,           Visible | Tab | Group,
                 Tab,         Visible | Tab | Disable, Visible,
                 Group | Tab, Visible | Tab,           Visible | Group};
    for (U i = 0; i < 9; i++)
        items[i + 1] = button(p, i + 10, flags[i]);
    for (U i = 0; i < COUNT(items); i++)
        scan(p, items[i]);
    ShowWindow(p, 8);
    for (U i = 0; i < COUNT(items); i++)
        scan(p, items[i]);
    ShowWindow(items[4], 8);
    EnableWindow(items[5], 1);
    for (U i = 0; i < COUNT(items); i++)
        scan(p, items[i]);
    SetWindowPos(items[8], 0, 0, 0, 0, 0, 19);
    for (U i = 0; i < COUNT(items); i++)
        scan(p, items[i]);
    finish_tree(p);
}
