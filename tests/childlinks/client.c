#include "../childfocus/api.h"
static U enabled;
static H current;
static int count(H h, Word parent) {
    note(99);
    note(h == current);
    note(GetParent(h) == (H)parent);
    return 1;
}
static Word proc(H h, U m, Word w, Word l) {
    if (enabled && (m == 129 || m == 131 || m == 1 || m == 2 || m == 130)) {
        H r = GetParent(h);
        if (r) {
            current = h;
            note(m);
            note(IsChild(r, h));
            note(GetWindow(r, 5) == h);
            note(GetTopWindow(r) == h);
            note(FindWindowExW(r, 0, child_name, 0) == h);
            note(GetDlgItem(r, 11) == h);
            note(ChildWindowFromPoint(r, (Point){6, 6}) == h);
            note(EnumChildWindows(r, count, (Word)r) != 0);
        }
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    H r = open_view(proc);
    enabled = 1;
    H a = item(r, 11);
    CHECK(DestroyWindow(a), 8);
    enabled = 0;
    finish_tree(r);
}
