#include "../childtree/api.h"
static Word queue(H h, U m, Word w, Word l) {
    if (m == Detail || m == Other)
        return GetDlgCtrlID(h) + w * 2 + l;
    return DefWindowProcW(h, m, w, l);
}
static void get(H h, int remove) {
    Message m;
    if (!PeekMessageW(&m, h, Detail, Other, remove)) {
        note(0);
        return;
    }
    note(1);
    note(GetDlgCtrlID(m.hwnd));
    note(m.msg);
    note(m.wp);
    note(m.lp);
    if (remove)
        note(DispatchMessageW(&m));
}
void start(void) {
    H r = start_tree(queue, queue);
    H a = item(r, 11), b = item(r, 22), c = item(a, 33);
    CHECK(PostMessageW(b, Detail, 1, 2), 5);
    CHECK(PostMessageW(c, Other, 3, 4), 6);
    CHECK(PostMessageW(a, Detail, 5, 6), 7);
    CHECK(PostMessageW(r, Detail, 7, 8), 8);
    get(a, 0);
    get(a, 1);
    get(a, 1);
    get(a, 1);
    get(r, 1);
    get(r, 1);
    get(r, 1);
    CHECK(PostMessageW(c, Detail, 7, 11), 9);
    CHECK(DestroyWindow(c), 10);
    get(0, 1);
    get(0, 1);
    OBS(!!PostMessageW(c, Detail, 0, 0));
    OBS(SendMessageW(c, Detail, 0, 0));
    finish_tree(r);
}
