// CBS_DROPDOWNLIST driven by messages sent to our own controls.
#include "../btnclass/api.h"
enum {
    EditSel = 0x140,
    LimitText,
    SetEditSel,
    AddString,
    DeleteString,
    Directory,
    GetCount,
    GetCur,
    GetText,
    GetLength,
    InsertString,
    Reset,
    FindString,
    SelectString,
    SetCur,
    ShowDrop,
    GetData,
    SetData,
    DropRect,
    SetHeight,
    GetHeight,
    SetExtended,
    GetExtended,
    Dropped,
    FindExact,
    SetLocale,
    GetLocale,
    GetTop,
    SetTop,
    GetExtent,
    SetExtent,
    GetWidth,
    SetWidth,
    InitStorage,
    DropList = 3,
    CbSort = 0x100,
    CbStrings = 0x200,
    FreeHeight = 0x400,
    Down = 0x100,
    Up = 0x101,
    Char = 0x102
};
static inline H combo(H p, U id, U flags) {
    H c = CreateWindowExW(0, L"CoMbObOx", L"初期", Child | DropList | flags, 3, 4, 84, 100, p,
                          (H)(Word)id, owner(), 0);
    CHECK(c, 3);
    return c;
}
static inline U send(H h, U m, Word w, Word l) {
    return (U)SendMessageW(h, m, w, l);
}
static inline U append(H c, const W *text) {
    return send(c, AddString, 0, (Word)text);
}
static inline void seed(H c, U n) {
    W t[2] = {'a', 0};
    for (U i = 0; i < n; i++) {
        t[0] = 'a' + i;
        CHECK(append(c, t) == i, 5);
    }
}
static inline void snapshot(H c) {
    note(msg(c, GetCount, 0));
    note(msg(c, GetCur, 0));
    note(msg(c, GetTop, 0));
    note(msg(c, Dropped, 0));
}
static inline U letter(H c, U i) {
    W t[32] = {0};
    send(c, GetText, i, (Word)t);
    return t[0];
}
static inline void label(H c) {
    W t[32] = {0};
    note(GetWindowTextLengthW(c));
    note(GetWindowTextW(c, t, 32));
    note(t[0]);
}
static inline U search(H h, U m, U at, const W *s) {
    return send(h, m, at, (Word)s);
}
static inline void focus_combo(H p, H c) {
    ShowWindow(p, 8);
    SetFocus(c);
}
static inline void key(H c, U v) {
    note(msg(c, Down, v));
    note(msg(c, Up, v));
    note(msg(c, GetCur, 0));
    note(msg(c, Dropped, 0));
}
static inline Word commands(H h, U m, Word w, Word l) {
    if (m == Command) {
        H c = (H)l;
        note(w);
        note(msg(c, GetCur, 0));
        note(msg(c, Dropped, 0));
        note(GetFocus() == c);
        return 0;
    }
    return basic(h, m, w, l);
}
