// Win32 list messages sent only to our own off-screen windows.
#include "../btnclass/api.h"
enum {
    AddString = 0x180,
    InsertString,
    DeleteString,
    SelItemRangeEx,
    Reset,
    SetSel,
    SetCur,
    GetSel,
    GetCur,
    GetText,
    GetLength,
    GetCount,
    SelectString,
    Directory,
    GetTop,
    FindString,
    GetSelCount,
    GetSelItems,
    SetTabs,
    GetExtent,
    SetExtent,
    SetColumn,
    AddFile,
    SetTop,
    GetRect,
    GetData,
    SetData,
    SelItemRange,
    SetAnchor,
    GetAnchor,
    SetCaret,
    GetCaret,
    SetHeight,
    GetHeight,
    FindExact,
    SetLocale = 0x1a5,
    GetLocale,
    SetCount,
    InitStorage,
    FromPoint,
    LsNotify = 1,
    LsSort = 2,
    Multi = 8,
    Strings = 0x40,
    FreeHeight = 0x100,
    Extended = 0x800,
    NoSel = 0x4000,
    Down = 0x100,
    Up = 0x101,
    Char = 0x102
};
static inline H list(H parent, U id, U flags) {
    H c = CreateWindowExW(0, L"LiStBoX", L"初期", Child | flags, 3, 4, 84, 60, parent, (H)(Word)id,
                          owner(), 0);
    CHECK(c, 3);
    return c;
}
static inline U send(H h, U m, Word w, Word l) {
    return (U)SendMessageW(h, m, w, l);
}
static inline U append(H h, const W *text) {
    return send(h, AddString, 0, (Word)text);
}
static inline void seed(H c, U count) {
    W name[4] = {'a', 0};
    for (U i = 0; i < count; ++i) {
        name[0] = 'a' + i;
        CHECK(append(c, name) == i, 4);
    }
}
static inline void snapshot(H c) {
    note(msg(c, GetCount, 0));
    note(msg(c, GetCur, 0));
    note(msg(c, GetCaret, 0));
    note(msg(c, GetAnchor, 0));
    note(msg(c, GetTop, 0));
}
static inline void selection(H c) {
    note(msg(c, GetSelCount, 0));
    note(msg(c, GetCur, 0));
    note(msg(c, GetCaret, 0));
    note(msg(c, GetAnchor, 0));
    U chosen = 0;
    for (U i = 0; i < msg(c, GetCount, 0) && i < 20; ++i)
        if (msg(c, GetSel, i) == 1)
            chosen |= 1u << i;
    note(chosen);
}
static inline void indices(H c, U count) {
    U found[8];
    for (U i = 0; i < 8; ++i)
        found[i] = 0x55555555;
    note(send(c, GetSelItems, count, (Word)found));
    for (U i = 0; i < 8; ++i)
        note(found[i]);
}
static inline U code(U x, U y) {
    return (x & 65535) | (y << 16);
}
static inline U letter(H c, U i) {
    W s[64] = {0};
    send(c, GetText, i, (Word)s);
    return s[0];
}
static inline void string(H c, U i) {
    W out[64];
    for (U j = 0; j < 64; ++j)
        out[j] = 0x5555;
    note(msg(c, GetLength, i));
    note(send(c, GetText, i, (Word)out));
    for (U j = 0; j < 6; ++j)
        note(out[j]);
}
static inline U search(H h, U m, U at, const W *s) {
    return send(h, m, at, (Word)s);
}
