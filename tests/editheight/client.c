// Resize the formatting rectangle to precisely one line, measured
// with the font of the running system. Keep the rest of the client tall.
#include "../multiline/field.h"
static void state(void) {
    snapshot();
    notifications();
    note(msg(CanUndo, 0, 0));
}
void start(void) {
    open_field(0x1080, 228, 106);
    CHECK(msg(SetText, 0, (Q)L"行\r\n本"), 7);
    D a = msg(Pos, 0, 0), b = msg(Pos, 3, 0);
    int height = (int)(b >> 16) - (int)(a >> 16);
    CHECK(height > 0 && height <= 100, 8);
    int r[4] = {4, 2, 204, 2 + height};
    msg(SetRectNP, 0, (Q)r);
    CHECK(msg(SetText, 0, (Q)L"ABC"), 9);
    msg(SetSel, 3, 3);
    state();
    msg(Character, 'D', 0);
    state();
    msg(Character, 13, 0);
    state();
    msg(SetSel, 1, 2);
    msg(Replace, 1, (Q)L"X\r\nY");
    state();
    CHECK(msg(SetText, 0, (Q)L"ABC\r\nDEF"), 10);
    state();
    msg(SetSel, 3, 5);
    msg(Replace, 1, (Q)L" ");
    state();
    msg(Limit, 8, 0);
    msg(SetSel, 7, 7);
    msg(Replace, 1, (Q)L"漢字");
    state();
    note(msg(Undo, 0, 0));
    state();
    done();
}
