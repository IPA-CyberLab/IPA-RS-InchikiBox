#include "../btnclass/api.h"
static Word proc(H h, U m, Word w, Word l) {
    if (m == Command) {
        note(w);
        inspect((H)l);
        return 0;
    }
    return basic(h, m, w, l);
}
static void key(H h, U code, U key) {
    msg(h, code, key);
    inspect(h);
}
void start(void) {
    H p = open_view(proc), a = button(p, 10, 3 | Visible);
    ShowWindow(p, 8);
    const U keys[] = {13, 65, 9, 27, 37};
    for (unsigned i = 0; i < COUNT(keys); i++) {
        key(a, 256, 32);
        key(a, 256, keys[i]);
        key(a, 257, keys[i]);
        key(a, 257, 32);
    }
    key(a, 256, 32);
    key(a, 0x215, 0);
    key(a, 257, 32);
    ReleaseCapture();
    key(a, 256, 32);
    EnableWindow(a, 0);
    inspect(a);
    key(a, 257, 32);
    key(a, 256, 32);
    key(a, 257, 32);
    finish_tree(p);
}
