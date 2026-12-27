#include "../cbmeta/api.h"
void start(void) {
    H p = open_view(basic), c = combo(p, 10, 0);
    Rect r;
    note(msg(c, GetWidth, 0));
    U sizes[] = {1, 32, 40, 84, 128, 192, 48, 0, 96, 86, 90};
    for (U i = 0; i < COUNT(sizes); i++) {
        note(msg(c, SetWidth, sizes[i]));
        note(msg(c, GetWidth, 0));
        note(send(c, DropRect, 0, (Word)&r));
        note(r.right - r.x);
        note(r.bottom - r.y);
    }
    finish_tree(p);
}
