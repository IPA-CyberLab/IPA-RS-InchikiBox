#include "api.h"
static void describe(H h, H parent, H root) {
    note(!!IsWindow(h));
    note(!!IsWindowUnicode(h));
    note(GetParent(h) == parent);
    note(GetAncestor(h, 1) == parent);
    note(GetAncestor(h, 2) == root);
    note(GetAncestor(h, 3) == root);
    note(!!IsChild(root, h));
    note(!!IsChild(h, root));
    note(!!IsChild(parent, h));
    note(!!IsChild(h, h));
    note(!!IsChild(GetDesktopWindow(), h));
    note(GetDlgCtrlID(h));
    note(GetWindowLongW(h, -12));
    note(GetWindowLongPtrW(h, -8) == (Word)parent);
    note(GetWindowLongW(h, -16));
    note(GetWindowLongW(h, -20));
    note(!GetWindow(h, 4));
    U pid = 0;
    note(GetWindowThreadProcessId(h, &pid) == GetCurrentThreadId());
    note(pid == GetCurrentProcessId());
    note(!IsWindowVisible(h));
    note(!!IsWindowEnabled(h));
}
void start(void) {
    H r = start_tree(basic, basic);
    H a = item(r, 17);
    H b = add(r, 39, L"二番目", 27, 9, 65, 43, Disable, SkipParent);
    H c = item(b, 53);
    describe(a, r, r);
    describe(b, r, r);
    describe(c, b, r);
    note(GetDlgItem(r, 17) == a);
    note(GetDlgItem(r, 39) == b);
    note(GetDlgItem(b, 53) == c);
    OBS(!!GetDlgItem(r, 53));
    OBS(!!GetDlgItem(a, 17));
    note(GetDlgCtrlID(r));
    note(!!IsChild(r, r));
    note(!!IsChild(a, b));
    note(!!IsChild(a, c));
    note(!!IsChild(b, a));
    note(!!IsChild(0, a));
    note(!!IsChild(0, r));
    note(!!IsChild(r, 0));
    OBS(!!UnregisterClassW(child_name, owner()));
    CHECK(DestroyWindow(b), 5);
    note(!!IsWindow(a));
    note(!!IsWindow(b));
    note(!!IsWindow(c));
    note(!!IsChild(r, c));
    note(GetDlgItem(r, 39) == 0);
    finish_tree(r);
}
