#include "../childtree/api.h"
static H kids[3];
static H root;
static Word track(H h, U m, Word w, Word l) {
    U code = m == 129      ? 1
             : m == 0x83   ? 2
             : m == 1      ? 3
             : m == 5      ? 4
             : m == 3      ? 5
             : m == 2      ? 6
             : m == 130    ? 7
             : m == Notice ? 8
                           : 0;
    if (code) {
        note(100 * code + GetDlgCtrlID(h));
        if (m == Notice) {
            note((U)w);
            note((U)GetDlgCtrlID((H)l) + 100 * !!IsWindow((H)l));
        }
        if (m == 2 || m == 130) {
            U bits = !!IsWindow(h) + 2 * !!IsWindow(root);
            for (U i = 0; i < 3; i++)
                bits |= !!IsWindow(kids[i]) << (2 + i);
            note(bits);
        }
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    root = start_tree(track, track);
    kids[0] = item(root, 11);
    kids[1] = item(root, 12);
    kids[2] = item(kids[0], 13);
    note(999);
    CHECK(DestroyWindow(kids[1]), 5);
    note(998);
    kids[1] = add(root, 22, L"非通知", 7, 9, 65, 42, 0, SkipParent);
    note(997);
    CHECK(DestroyWindow(root), 6);
    note(!!IsWindow(root));
    for (U i = 0; i < 3; i++)
        note(!!IsWindow(kids[i]));
    done();
}
