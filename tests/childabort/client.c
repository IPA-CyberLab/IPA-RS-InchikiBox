#include "../childtree/api.h"
static U mode;
static H last;
static Word parent(H h, U m, Word w, Word l) {
    if (m == Notice) {
        note(10 + (w & 0xffff));
        note(w >> 16);
        note((H)l == last);
    }
    return DefWindowProcW(h, m, w, l);
}
static Word proc(H h, U m, Word w, Word l) {
    if (m == 129) {
        last = h;
        note(1);
        note(GetDlgCtrlID(h));
        note(GetDlgItem(GetParent(h), 41) == h);
        if (mode == 0)
            return 0;
    }
    if (m == 1) {
        note(2);
        if (mode == 1)
            return ~(Word)0;
    }
    if (m == 2 || m == 130) {
        note(m == 2 ? 3 : 4);
        note(!!IsWindow(h));
        note(GetParent(h) != 0);
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    H r = start_tree(parent, proc);
    for (mode = 0; mode < 3; mode++) {
        H h = CreateWindowExW(0, child_name, L"子", Child, 2, 3, 30, 18, r, (H)41, owner(), 0);
        note(!!h);
        if (h)
            CHECK(DestroyWindow(h), 4);
        note(!IsWindow(last));
        note(!GetDlgItem(r, 41));
        note(!!IsWindow(r));
    }
    OBS(!!CreateWindowExW(0, child_name, L"子", Child, 2, 3, 30, 18, 0, (H)41, owner(), 0));
    OBS(!!CreateWindowExW(0, child_name, L"子", Child, 2, 3, 30, 18, last, (H)41, owner(), 0));
    finish_tree(r);
}
