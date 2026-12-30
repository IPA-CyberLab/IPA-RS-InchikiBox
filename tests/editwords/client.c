// Observe the full sequence of line starts around changes to a
// materialized break. Missing rows are reported as DWORD(-1).
#include "../multiline/field.h"
static void report(void) {
    D n = msg(CountLines, 0, 0);
    note(n);
    note(msg(Length, 0, 0));
    for (D i = 0; i < 5; i++) {
        D at = msg(LineIndex, i, 0);
        note(at);
        note(i < n ? msg(LineLength, at, 0) : 0xffffffffu);
    }
    note(msg(GetSel, 0, 0));
}
void start(void) {
    open_field(0x1040, 120, 126);
    CHECK(msg(SetText, 0, (Q)L"alpha beta 123 abcdefghijklmnop qrs\r\nNew line"), 7);
    report();
    int box[4] = {4, 2, 119, 110};
    msg(SetRectNP, 0, (Q)box);
    report();
    msg(FmtLines, 1, 0);
    report();
    msg(SetSel, 1, 1);
    msg(Replace, 1, (Q)L"abc");
    report();
    msg(FmtLines, 0, 0);
    report();
    msg(FmtLines, 1, 0);
    report();
    msg(Undo, 0, 0);
    report();
    notifications();
    done();
}
