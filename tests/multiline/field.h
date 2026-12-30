// Unicode EDIT using the actual Win64 message ABI, with no SDK headers.
#include "../ownerbox/dialog.h"
enum {
    SetText = 12,
    GetText,
    Length,
    Code = 0x87,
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
    CountLines,
    LineIndex,
    LineLength = 0xc1,
    Replace,
    GetLine = 0xc4,
    Limit,
    CanUndo,
    Undo,
    FmtLines,
    LineFrom,
    FirstVisible = 0xce,
    ReadOnly,
    GetLimit = 0xd5,
    Pos,
    CharAt,
    Key = 256,
    Character = 258
};
static H field, root;
static D changes, updates, maxtext, order;
static Q parent(H h, D msg, Q wp, Q lp) {
    if (msg == 0x111 && (W)wp == 23) {
        D op = (W)(wp >> 16);
#ifdef FIELD_EVENT
        FIELD_EVENT(op);
#endif
        if (op == 0x300)
            changes++;
        if (op == 0x400)
            updates++;
        if (op == 0x501)
            maxtext++;
        if (op == 0x300 || op == 0x400 || op == 0x501)
            order = order * 10 + (op >> 8);
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static __attribute__((unused)) void notifications(void) {
    note(changes);
    note(updates);
    note(maxtext);
    note(order);
    changes = updates = maxtext = order = 0;
}
static void open_field(D style, int width, int height) {
    H instance = GetModuleHandleW(0);
    Class c = {.name = L"TestLines", .proc = parent, .instance = instance, .brush = (H)16};
    CHECK(RegisterClassW(&c), 1);
    root = CreateWindowExW(0, c.name, L"複数行", 0x10cf0000, 50, 60, 492, 260, 0, 0, instance, 0);
    CHECK(root, 2);
    field = CreateWindowExW(0, L"EDIT", L"", 0x50810004 | style, 14, 12, width, height, root, (H)23,
                            instance, 0);
    CHECK(field, 3);
    SetFocus(field);
    CHECK(GetFocus() == field, 4);
    changes = updates = maxtext = order = 0;
}
static Q msg(D op, Q wp, Q lp) {
    return SendMessageW(field, op, wp, lp);
}
static D checksum(const W *s, D count) {
    D h = 5;
    for (D i = 0; i < count; ++i)
        h = h * 131 + s[i];
    return h;
}
static __attribute__((unused)) void snapshot(void) {
    W text[140];
    D n = msg(GetText, COUNT(text), (Q)text);
    CHECK(n < COUNT(text) && !text[n] && n == msg(Length, 0, 0), 5);
    note(n);
    note(checksum(text, n));
    note(msg(CountLines, 0, 0));
    note(msg(GetSel, 0, 0));
}
static void done(void) {
    CHECK(DestroyWindow(root), 6);
    finish();
}
