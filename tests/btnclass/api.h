// Native comparison of predefined child controls. Window handles and
// callback addresses are compared for identity, never recorded as numbers.
#include "../childfocus/api.h"
API int CheckDlgButton(H, int, U);
API U IsDlgButtonChecked(H, int);
API int CheckRadioButton(H, int, int, int);
API H GetNextDlgTabItem(H, H, int);
API H GetNextDlgGroupItem(H, H, int);
API U GetDlgItemInt(H, int, int *, int);
API int SetDlgItemInt(H, int, U, int);
enum {
    GetCheck = 0xf0,
    SetCheck,
    GetState,
    SetState,
    SetStyle,
    Click,
    GetImage,
    SetImage,
    DlgCode = 0x87,
    Tab = 0x10000,
    Group = 0x20000,
    Notify = 0x4000,
    Command = 0x111
};
static inline H ctrl(H p, U id, const W *name, const W *text, U style) {
    H c = CreateWindowExW(0, name, text, Child | style, 3, 4, 60, 20, p, (H)(Word)id, owner(), 0);
    CHECK(c, 3);
    return c;
}
static inline H button(H p, U id, U style) {
    return ctrl(p, id, L"button", L"選択", style);
}
static inline U msg(H c, U code, Word w) {
    return (U)SendMessageW(c, code, w, 0);
}
static inline U state(H c) {
    return msg(c, GetState, 0);
}
static inline U check(H c) {
    return msg(c, GetCheck, 0);
}
static inline U style(H c) {
    return (U)GetWindowLongW(c, -16);
}
static inline void inspect(H c) {
    note(state(c));
    note(pack(GetFocus(), GetCapture(), GetActiveWindow(), 0));
}
static inline U pressed(H h) {
    return check(h) | ((style(h) & Tab) ? 4 : 0);
}
