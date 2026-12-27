#include "../lbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = list(p, 10, FreeHeight);
    seed(c, 4);
    U size[] = {16, 1, 20, 0, 19, 255, 256, 257, 32767, 65536, 65537, 0xffffffff};
    for (U i = 0; i < COUNT(size); ++i) {
        note(send(c, SetHeight, 111, size[i]));
        note(msg(c, GetHeight, 0));
        note(msg(c, GetHeight, 4));
        note(msg(c, GetHeight, -1));
    }
    note(send(c, SetHeight, -1, 19));
    note(msg(c, GetHeight, 0));
    U widths[] = {10, 0, 11, 320, 4096, 0xffffffff};
    for (U i = 0; i < COUNT(widths); i++) {
        note(msg(c, SetExtent, widths[i]));
        note(msg(c, GetExtent, 0));
    }
    note(send(c, SetHeight, 0, 20));
    H g = list(p, 11, 0);
    Rect r;
    CHECK(GetClientRect(g, &r), 5);
    U init = msg(g, GetHeight, 0);
    note(init);
    note(r.bottom);
    note(r.right);
    note(send(g, SetHeight, 0, 19));
    CHECK(GetClientRect(g, &r), 5);
    note(r.bottom);
    CHECK(MoveWindow(g, 2, 3, 84, 58, 0), 6);
    CHECK(GetClientRect(g, &r), 5);
    note(r.bottom);
    finish_tree(p);
}
