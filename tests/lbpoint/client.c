#include "../lbmeta/api.h"
static void points(H c) {
    int y[] = {-21, -5, -1, 0, 1, 19, 20, 31, 39, 40, 50, 59, 60, 64, 83, 101, 200};
    for (U i = 0; i < COUNT(y); i++)
        note(send(c, FromPoint, 0, code(42, y[i])));
    int x[] = {-1, 0, 83, 84, 103};
    for (U i = 0; i < COUNT(x); i++)
        note(send(c, FromPoint, 0, code(x[i], 21)));
}
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    send(c, SetHeight, 0, 20);
    points(c);
    seed(c, 2);
    points(c);
    for (U i = 0; i < 6; ++i)
        append(c, L"続");
    points(c);
    msg(c, SetTop, 3);
    points(c);
    finish_tree(p);
}
