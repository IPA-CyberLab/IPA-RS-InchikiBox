// Undo and redo an insertion or replacement separated from a soft break.
// The saved text never contains CR LF. Any such boundary is materialized.
#include "../multiline/field.h"
static void record(void) {
    snapshot();
    note(msg(CanUndo, 0, 0));
    note(msg(GetModify, 0, 0));
}
static void inspect(D left, D right, const W *s) {
    CHECK(msg(SetText, 0, (Q)L"abc def ghi jkl mno pqr stu vwx yz"), 7);
    msg(SetSel, left, right);
    msg(Replace, 1, (Q)s);
    record();
    msg(FmtLines, 1, 0);
    record();
    msg(Undo, 0, 0);
    record();
    msg(Undo, 0, 0);
    record();
    msg(FmtLines, 0, 0);
    record();
}
void start(void) {
    open_field(0x1040, 120, 128);
    inspect(2, 2, L"XY");
    inspect(3, 6, L"W");
    inspect(18, 18, L"123");
    notifications();
    done();
}
