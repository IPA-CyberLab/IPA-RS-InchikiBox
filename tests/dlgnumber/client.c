#include "../btnclass/api.h"
static U length, capacity;
static Word proc(H h, U m, Word w, Word l) {
    if (m == 13)
        capacity = w;
    if (m == 12) {
        length = 0;
        const W *s = (const W *)l;
        while (s[length])
            length++;
    }
    return basic(h, m, w, l);
}
static void try_number(H p, U n, int sign) {
    OBS(SetDlgItemInt(p, 10, n, sign));
    W text[64];
    note(GetDlgItemTextW(p, 10, text, 64));
    note(length);
    note(text[0]);
    note(text[length ? length - 1 : 0]);
    int ok = 7;
    OBS(GetDlgItemInt(p, 10, &ok, sign));
    note(ok);
    note(capacity);
}
void start(void) {
    H p = open_view(proc);
    item(p, 10);
    try_number(p, 0, 0);
    try_number(p, 1234, 1);
    try_number(p, -1, 0);
    try_number(p, -1, 1);
    try_number(p, 0x80000000, 1);
    try_number(p, 0x7fffffff, 1);
    try_number(p, 0x80000000, 0);
    int ok = 7;
    OBS(SetDlgItemInt(p, 11, 22, 1));
    OBS(GetDlgItemInt(p, 11, &ok, 0));
    note(ok);
    OBS(GetDlgItemInt(p, 10, 0, 0));
    finish_tree(p);
}
