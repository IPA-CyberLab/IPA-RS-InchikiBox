#include "../childtree/api.h"
static H root, a, b, c, extra;
static U mode;
static int visit(H h, Word lp) {
    CHECK(lp == 0x4444555566667777ull, 4);
    note(GetDlgCtrlID(h));
    if (mode == 1)
        return 0;
    if (mode == 2 && h == a) {
        CHECK(DestroyWindow(b), 5);
        extra = item(root, 55);
    }
    if (mode == 3 && h == a)
        CHECK(SetWindowPos(extra, 0, 0, 0, 0, 0, 19), 6);
    return 1;
}
static void walk(H start) {
    SetLastError(MARK);
    int ok = EnumChildWindows(start, visit, 0x4444555566667777ull);
    note(99);
    note(!!ok);
    if (mode < 2)
        note(GetLastError());
}
void start(void) {
    root = start_tree(basic, basic);
    a = item(root, 11);
    b = item(root, 22);
    c = item(root, 33);
    item(a, 14);
    item(a, 15);
    H nested = item(b, 24);
    item(nested, 25);
    walk(root);
    walk(b);
    walk(c);
    mode = 1;
    walk(root);
    mode = 2;
    walk(root);
    note(!!IsWindow(b));
    note(!!IsWindow(extra));
    mode = 3;
    walk(root);
    mode = 0;
    walk(root);
    OBS(!!EnumChildWindows(b, visit, 0x4444555566667777ull));
    finish_tree(root);
}
