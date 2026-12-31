// Separate the effect of control height from the life of the caret.
// Positions are client-relative. No user input or system font is copied.
#include "../caret/api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
API Word SendMessageW(H, U, Word, Word);
API H SetFocus(H);
static void field(U v) {
    if (pos)
        append(",");
    number((W)v);
}
static void sample(H h, int height, U style) {
    H e = CreateWindowExW(0, L"EDIT", L"Abc", 0x50000080 | style, 0, 0, 72, height, h, (H)1,
                          GetModuleHandleW(0), 0);
    CHECK(e, 4);
    SetFocus(e);
    SendMessageW(e, 0xb1, 1, 1);
    Rect client, fmt = {-1, -1, -1, -1};
    Info before = {.bytes = sizeof before};
    Point a, b;
    CHECK(GetClientRect(e, &client) && GetGUIThreadInfo(GetCurrentThreadId(), &before) &&
              GetCaretPos(&a),
          5);
    SendMessageW(e, 0xb2, 0, (Word)&fmt);
    U at = SendMessageW(e, 0xd6, 1, 0);
    field(height);
    field(client.bottom);
    field(fmt.y);
    field(fmt.bottom);
    field(at);
    field(at >> 16);
    field(before.caret == e);
    field(before.rect.x);
    field(before.rect.y);
    field(before.rect.bottom);
    field(a.x);
    field(a.y);
    SetFocus(0);
    CHECK(GetCaretPos(&b), 6);
    field(b.x);
    field(b.y);
    CHECK(DestroyWindow(e), 7);
}
void start(void) {
    H h = popup(-320, -240);
    ShowWindow(h, 8);
    sample(h, 18, 0);
    sample(h, 20, 0);
    sample(h, 26, 0);
    sample(h, 40, 0);
    sample(h, 10, 0);
    sample(h, 26, 0x800000);
    CHECK(DestroyWindow(h), 8);
    finish(0);
}
