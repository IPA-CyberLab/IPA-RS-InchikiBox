// Native observations use only our own unowned popups and child windows.
// Keep all coordinate pairs within the top-left of the working area.
// Normalize the two class atoms allocated by the host session.
#include "../childtree/api.h"
API int GetWindowPlacement(H, void *);
API int SetWindowPlacement(H, const void *);
API int GetWindowInfo(H, void *);
API int IsIconic(H);
API int IsZoomed(H);
static W root_atom, leaf_atom;
static H begin(void) {
    root_atom = setup(parent_name, basic, 0, 0);
    leaf_atom = setup(child_name, basic, 0, 0);
    H r =
        CreateWindowExW(0, parent_name, L"窓の位置", 0x80000000, 17, 19, 128, 72, 0, 0, owner(), 0);
    CHECK(r, 10);
    return r;
}
static void query(H h, U info, U size) {
    // 44-byte WINDOWPLACEMENT or 60-byte WINDOWINFO, plus a canary.
    // Do not require a particular value in unmodified fields.
    U buf[16];
    for (U i = 0; i < COUNT(buf); i++)
        buf[i] = MARK + i;
    buf[0] = size;
    SetLastError(MARK);
    int rc = info ? GetWindowInfo(h, buf) : GetWindowPlacement(h, buf);
    U err = GetLastError();
    note(rc);
    note(err);
    if (info && rc) {
        U atom = buf[14] & 65535;
        buf[14] = (buf[14] & 0xffff0000) | (atom == root_atom ? 1 : atom == leaf_atom ? 2 : 0);
    }
    for (U i = 0; i < (info ? 16u : 12u); i++)
        note(buf[i]);
}
static void snapshot(H h, U info) {
    query(h, info, info ? 60 : 44);
    OBS(IsIconic(h));
    OBS(IsZoomed(h));
    note(IsWindowVisible(h));
}
static inline void life(U info, U which) {
    H r = begin(), h = r;
    if (which == 1 || which == 2) {
        h = item(r, 1);
        if (which == 2) {
            ShowWindow(h, 8);
            h = add(h, 2, L"中", -3, -1, 18, 13, 0, SkipParent);
        }
    }
    if (which == 3)
        EnableWindow(r, 0);
    snapshot(h, info);
    if (h != r)
        ShowWindow(h, 8);
    ShowWindow(r, 8);
    snapshot(h, info);
    CHECK(MoveWindow(h, 12, 9, 69, 42, 0), 11);
    snapshot(h, info);
    ShowWindow(r, 0);
    snapshot(h, info);
    finish_tree(r);
}
static inline void invalid(U info) {
    H r = begin(), h = item(r, 1);
    CHECK(DestroyWindow(h), 12);
    snapshot(h, info);
    snapshot(0, info);
    snapshot((H)0x12345678, info);
    finish_tree(r);
}
static inline void lengths(U info, U odd) {
    H r = begin();
    U length = info ? 60 : 44;
    query(r, info, odd ? 1 : 0);
    query(r, info, odd ? length - 4 : length - 1);
    query(r, info, odd ? length + 4 : length + 1);
    query(r, info, odd ? 64 : ~0u);
    finish_tree(r);
}
static inline void moving(U info) {
    H r = begin();
    H p = add(r, 1, L"間", 4, 5, 72, 54, Visible, 0);
    H h = add(p, 2, L"子", -9, 7, 33, 17, Visible, SkipParent);
    snapshot(h, info);
    CHECK(MoveWindow(p, 6, 7, 90, 56, 0), 13);
    snapshot(h, info);
    CHECK(MoveWindow(r, 21, 22, 99, 60, 0), 14);
    snapshot(h, info);
    EnableWindow(h, 0);
    snapshot(h, info);
    finish_tree(r);
}
static inline void assign(U show, U which) {
    H r = begin(), h = r;
    if (which == 1)
        h = item(r, 1);
    U c[11] = {44, 0, show, 15, 11, 4, 5, 11, 23, 91, 67};
    if (which == 2)
        c[1] = 2;
    if (which == 3)
        c[1] = 1;
    if (which == 4)
        c[0] = 0;
    if (which == 5)
        c[0] = 43;
    snapshot(h, 0);
    OBS(SetWindowPlacement(h, c));
    for (U i = 0; i < COUNT(c); ++i)
        note(c[i]);
    snapshot(h, 0);
    Rect rc;
    CHECK(GetWindowRect(h, &rc), 15);
    note(rc.x);
    note(rc.y);
    note(rc.right);
    note(rc.bottom);
    CHECK(MoveWindow(h, 13, 27, 88, 48, 0), 16);
    snapshot(h, 0);
    finish_tree(r);
}
