#include "../childtree/api.h"
static H first, second;
static Word parent(H h, U m, Word w, Word l) {
    if (m == 1) {
        note(1);
        first = item(h, 71);
        second = item(h, 72);
        note(GetDlgItem(h, 71) == first);
        note(GetDlgItem(h, 72) == second);
        note(GetWindowLongPtrW(h, 0) == 0x8888111122223333ull);
        return 0;
    }
    if (m == Notice) {
        note(2);
        note((U)w);
        note(GetParent((H)l) == h);
        note(GetDlgItem(h, w >> 16) == (H)l);
        SetWindowLongPtrW(h, 0, 0x8888111122223333ull);
    }
    if (m == Detail) {
        note(3);
        note((U)w);
        return l + 7;
    }
    if (m == 2 || m == 130) {
        note(m);
        note(!!IsWindow(first));
        note(!!IsWindow(second));
    }
    return DefWindowProcW(h, m, w, l);
}
static Word proc(H h, U m, Word w, Word l) {
    if (m == 1) {
        note(4);
        note(GetDlgCtrlID(h));
        both(SendMessageW(GetParent(h), Detail, GetDlgCtrlID(h), 0x333311118888ffffull));
    }
    if (m == 2 || m == 130) {
        note(GetDlgCtrlID(h));
        note(m);
        note(IsWindow(GetParent(h)) != 0);
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    H r = start_tree(parent, proc);
    note(!!IsChild(r, first));
    note(!!IsChild(r, second));
    finish_tree(r);
}
