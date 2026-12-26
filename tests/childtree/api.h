#include "../classes/api.h"
typedef struct {
    int x, y;
} Point;
typedef int (*Each)(H, Word);
API H GetParent(H);
API H GetAncestor(H, U);
API H GetWindow(H, U);
API H GetTopWindow(H);
API H GetDesktopWindow(void);
API int IsChild(H, H);
API H GetDlgItem(H, int);
API int GetDlgCtrlID(H);
API int EnumChildWindows(H, Each, Word);
API H FindWindowExW(H, H, const W *, const W *);
API int GetWindowTextLengthW(H);
API int SetWindowTextW(H, const W *);
API U GetDlgItemTextW(H, int, W *, int);
API int SetDlgItemTextW(H, int, const W *);
API Word SendDlgItemMessageW(H, int, U, Word, Word);
API int PeekMessageW(Message *, H, U, U, U);
API int IsWindowVisible(H);
API int IsWindowEnabled(H);
API int EnableWindow(H, int);
API int GetWindowRect(H, Rect *);
API int ClientToScreen(H, Point *);
API int ScreenToClient(H, Point *);
API int MapWindowPoints(H, H, Point *, U);
API int SetWindowPos(H, H, int, int, int, int, U);
API int MoveWindow(H, int, int, int, int, int);
API H ChildWindowFromPoint(H, Point);
API H ChildWindowFromPointEx(H, Point, U);
API U GetWindowThreadProcessId(H, U *);
API U GetCurrentProcessId(void);
API U GetCurrentThreadId(void);
enum {
    Child = 0x40000000,
    Disable = 0x08000000,
    Visible = 0x10000000,
    SkipParent = 4,
    Notice = 0x210
};
static const W parent_name[] = L"Inchiki親窓", child_name[] = L"Inchiki子窓";
static inline unsigned number(H h) {
    return !h ? 0 : 1 + (U)GetDlgCtrlID(h);
}
static inline H start_tree(Proc parent, Proc child) {
    setup(parent_name, parent, 4, 8);
    setup(child_name, child, 8, 16);
    H h = CreateWindowExW(0, parent_name, L"親", 0x80000000, 17, 19, 128, 72, 0, 0, owner(), 0);
    CHECK(h, 2);
    return h;
}
static inline H add(H parent, U id, const W *title, int x, int y, int w, int h, U style, U ex) {
    H item = CreateWindowExW(ex, child_name, title, Child | style, x, y, w, h, parent, (H)(Word)id,
                             owner(), 0);
    CHECK(item, 3);
    return item;
}
static inline H item(H parent, U id) {
    return add(parent, id, L"子", 2, 3, 20, 16, 0, 0);
}
static inline void finish_tree(H h) {
    CHECK(DestroyWindow(h), 80);
    CHECK(UnregisterClassW(child_name, owner()), 81);
    CHECK(UnregisterClassW(parent_name, owner()), 82);
    done();
}
