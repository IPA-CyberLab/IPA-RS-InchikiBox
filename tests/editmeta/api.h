// Standard single-line EDIT controls, with an application-owned parent.
#include "../btnclass/api.h"
enum {
    GetSel = 0xb0,
    SetSel,
    GetRect,
    SetRect,
    SetRectNP,
    Scroll,
    LineScroll,
    ScrollCaret,
    GetModify,
    SetModify,
    GetLineCount,
    LineIndex,
    SetHandle,
    GetHandle,
    GetThumb,
    LineLength = 0xc1,
    Replace,
    GetLine = 0xc4,
    Limit,
    CanUndo,
    Undo,
    FmtLines,
    LineFrom,
    SetPassword = 0xcc,
    ClearUndo,
    FirstVisible,
    ReadOnly,
    GetPassword = 0xd2,
    SetMargins,
    GetMargins,
    GetLimit,
    AutoH = 128,
    EditRead = 0x800,
    Lower = 16,
    Upper = 8,
    Password = 32,
    Number = 0x2000
};
static inline H edit(H p, U id, const W *text, U flags) {
    return ctrl(p, id, L"Edit", text, AutoH | flags);
}
static inline U sel(H h) {
    return msg(h, GetSel, 0);
}
static inline U choose(H h, U first, U last) {
    return SendMessageW(h, SetSel, first, last);
}
static inline U replace(H h, U undo, const W *s) {
    return SendMessageW(h, Replace, undo, (Word)s);
}
static inline void inner(H h) {
    note(sel(h));
    note(!!msg(h, GetModify, 0));
    note(!!msg(h, CanUndo, 0));
}
static inline U content(H h) {
    W data[128];
    U n = GetWindowTextW(h, data, COUNT(data));
    U value = 0;
    CHECK(n < COUNT(data) && data[n] == 0, 4);
    for (U i = 0; i < n; i++)
        value = 31u * value + data[i];
    return value;
}
static inline void snap(H h) {
    note(GetWindowTextLengthW(h));
    note(content(h));
    inner(h);
}
static inline void letters(H h) {
    W data[128];
    U n = GetWindowTextW(h, data, COUNT(data));
    note(n);
    for (U i = 0; i < n; i++)
        note(data[i]);
}
static inline void type(H h, const W *s) {
    while (*s)
        SendMessageW(h, 0x102, *s++, 1);
}
