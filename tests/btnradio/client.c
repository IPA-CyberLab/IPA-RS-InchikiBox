#include "../btnclass/api.h"
static H group[7];
static void dump(void) {
    for (U i = 0; i < COUNT(group); i++)
        note(pressed(group[i]));
}
void start(void) {
    H p = open_view(basic);
    U types[] = {9 | Group | Tab, 9, 4, 9 | Disable, 9 | Group, 9, 3};
    for (U i = 0; i < COUNT(types); i++)
        group[i] = button(p, 10 + i, types[i] | Visible);
    ShowWindow(p, 8);
    dump();
    for (U i = 0; i < COUNT(types); i++)
        msg(group[i], SetCheck, 1);
    dump();
    msg(group[1], Click, 0);
    dump();
    msg(group[0], Click, 0);
    dump();
    msg(group[5], Click, 0);
    dump();
    msg(group[2], Click, 0);
    dump();
    ShowWindow(group[5], 0);
    msg(group[4], Click, 0);
    dump();
    msg(group[1], SetCheck, 0);
    msg(group[1], SetCheck, 1);
    dump();
    SetFocus(group[0]);
    dump();
    SetFocus(group[1]);
    dump();
    SetFocus(group[2]);
    dump();
    finish_tree(p);
}
