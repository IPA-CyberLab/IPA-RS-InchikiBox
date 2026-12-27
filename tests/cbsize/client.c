#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    Rect r;
    note(GetWindowRect(c, &r));
    note(r.right - r.x);
    note(r.bottom - r.y);
    note(GetClientRect(c, &r));
    bounds(&r);
    U indexes[] = {0, 1, 2, -1, -2, 30};
    for (U i = 0; i < COUNT(indexes); i++)
        note(msg(c, GetHeight, indexes[i]));
    seed(c, 6);
    note(send(c, DropRect, 0, (Word)&r));
    note(r.right - r.x);
    note(r.bottom - r.y);
    note(send(c, SetHeight, 0, 20));
    note(send(c, SetHeight, -1, 16));
    note(GetWindowRect(c, &r));
    note(r.right - r.x);
    note(r.bottom - r.y);
    note(GetClientRect(c, &r));
    bounds(&r);
    for (U i = 0; i < COUNT(indexes); i++)
        note(msg(c, GetHeight, indexes[i]));
    note(send(c, DropRect, 0, (Word)&r));
    note(r.right - r.x);
    note(r.bottom - r.y);
    finish_tree(p);
}
