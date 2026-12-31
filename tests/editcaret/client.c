// Use the application's own controls. Compare the insertion point with
// the origin of a character, so the report contains no font metrics.
#include "../caret/api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
API Word SendMessageW(H, U, Word, Word);
API H SetFocus(H);
API H GetFocus(void);
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
enum { Select = 0xb1, Replace = 0xc2, Position = 0xd6 };
static void inspect(H h, U at) {
    Info i = {.bytes = sizeof(Info)};
    Point p = {-1, -2};
    CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &i), 5);
    field(h == GetFocus());
    field(h == i.focus);
    field(!!i.caret);
    field(i.caret == h);
    field(i.flags & 1);
    field(i.rect.right > i.rect.x);
    field(i.rect.bottom > i.rect.y);
    field(!!GetCaretPos(&p));
    field(i.rect.x == p.x);
    field(i.rect.y == p.y);
    Word xy = h ? SendMessageW(h, Position, at, 0) : 0;
    field(h && (short)xy == p.x);
    field(h && (short)(xy >> 16) == p.y);
}
static H make(H root, U id, const W *text, U style) {
    H h = CreateWindowExW(0, L"EDIT", text, 0x50000000 | style, 1, id == 1 ? 0 : 19, 76,
                          id == 1 ? 18 : 42, root, (H)(Word)id, GetModuleHandleW(0), 0);
    CHECK(h, 4);
    return h;
}
void start(void) {
    H root = popup(-400, -300);
    H one = make(root, 1, L"A日bc", 0x80);
    H many = make(root, 2, L"Ab\r\n日本語", 4);
    ShowWindow(root, 8);
    SetFocus(one);
    inspect(one, 0);
    SendMessageW(one, Select, 2, 2);
    inspect(one, 2);
    field(!!HideCaret(one));
    inspect(one, 2);
    SendMessageW(one, Select, 1, 1);
    inspect(one, 1);
    field(!!ShowCaret(one));
    inspect(one, 1);
    SendMessageW(one, Select, 1, 3);
    inspect(one, 3);
    SendMessageW(one, Select, 3, 1);
    inspect(one, 1);
    SendMessageW(one, Replace, 1, (Word)L"日");
    inspect(one, 2);
    SetFocus(many);
    SendMessageW(many, Select, 4, 4);
    inspect(many, 4);
    SendMessageW(many, Select, 5, 5);
    inspect(many, 5);
    SetFocus(one);
    inspect(one, 2);
    SetFocus(0);
    inspect(0, 0);
    CHECK(DestroyWindow(root), 6);
    finish(0);
}
