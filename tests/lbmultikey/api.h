#include "../lbmeta/api.h"
static U changes;
static Word parent(H h, U m, Word w, Word l) {
    if (m == Command && (w >> 16) == 1) {
        changes++;
        return 0;
    }
    return basic(h, m, w, l);
}
static inline H interactive(H p, U flags) {
    H c = list(p, 10, FreeHeight | flags | Visible | LsNotify);
    seed(c, 7);
    send(c, SetHeight, 0, 20);
    ShowWindow(p, 8);
    SetFocus(c);
    return c;
}
static inline void keys(U mode) {
    H p = open_view(parent), c = interactive(p, mode);
    U input[] = {40, 40, 32, 34, 32, 38, 36, 35, 40, 32, 32};
    for (U i = 0; i < COUNT(input); i++) {
        msg(c, Down, input[i]);
        msg(c, Up, input[i]);
        selection(c);
        note(msg(c, GetTop, 0));
        note(changes);
    }
    msg(c, Char, 'c');
    selection(c);
    note(changes);
    finish_tree(p);
}
static inline void click(H c, U mods, U where) {
    send(c, 0x201, mods | 1, code(5, where));
    send(c, 0x202, mods, code(5, where));
    note(changes);
    selection(c);
}
static inline void clicks(U mode) {
    H p = open_view(parent), c = interactive(p, mode);
    click(c, 0, 24);
    click(c, 0, 44);
    click(c, 0, 44);
    click(c, 8, 4);
    click(c, 4, 24);
    click(c, 4, 44);
    click(c, 8, 24);
    click(c, 0, 24);
    send(c, 0x201, 1, code(5, 5));
    selection(c);
    send(c, 0x200, 1, code(5, 49));
    selection(c);
    send(c, 0x202, 0, code(5, 49));
    selection(c);
    note(changes);
    finish_tree(p);
}
