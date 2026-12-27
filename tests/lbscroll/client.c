#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 9);
    send(c, SetHeight, 0, 20);
    msg(c, SetTop, 5);
    msg(c, SetCur, 6);
    snapshot(c);
    note(search(c, InsertString, 0, L"新"));
    snapshot(c);
    note(search(c, InsertString, 5, L"前"));
    snapshot(c);
    note(msg(c, DeleteString, 0));
    snapshot(c);
    note(msg(c, DeleteString, 4));
    snapshot(c);
    note(msg(c, DeleteString, 8));
    snapshot(c);
    note(msg(c, DeleteString, 7));
    snapshot(c);
    note(!!MoveWindow(c, 0, 0, 84, 87, 0));
    snapshot(c);
    note(send(c, SetHeight, 0, 12));
    snapshot(c);
    note(!!MoveWindow(c, 0, 0, 84, 32, 0));
    snapshot(c);
    note(msg(c, SetCur, 6));
    snapshot(c);
    note(msg(c, SetTop, 2));
    snapshot(c);
    finish_tree(p);
}
