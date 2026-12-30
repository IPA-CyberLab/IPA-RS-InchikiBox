// Count inserted CR-CR-LF sequences. The exact number of visual lines
// is font dependent. Check that the original content survives each call.
#include "../multiline/field.h"
static const W original[] = L"alpha beta 123 abcdefghijklmnop qrs\r\nNew line";
static void report(void) {
    W text[256];
    D n = msg(GetText, COUNT(text), (Q)text), i = 0, j = 0, soft = 0;
    CHECK(n < COUNT(text), 7);
    while (i < n) {
        if (i + 2 < n && text[i] == 13 && text[i + 1] == 13 && text[i + 2] == 10) {
            soft++;
            i += 3;
        } else {
            CHECK(j + 1 < COUNT(original) && text[i] == original[j], 8);
            i++;
            j++;
        }
    }
    D lines = msg(CountLines, 0, 0);
    note(j + 1 == COUNT(original));
    note(!!soft);
    note(lines > 2);
    note(lines == soft + 2);
    note(msg(Length, 0, 0) == n);
    note(msg(GetSel, 0, 0));
    note(msg(GetModify, 0, 0));
    note(msg(CanUndo, 0, 0));
}
void start(void) {
    open_field(0x1040, 94, 110);
    CHECK(msg(SetText, 0, (Q)original), 9);
    msg(SetSel, 1, 6);
    report();
    note(msg(FmtLines, 1, 0));
    report();
    note(msg(FmtLines, 1, 0));
    report();
    note(msg(FmtLines, 0, 0));
    report();
    note(msg(FmtLines, 1, 0));
    report();
    int r[] = {4, 2, 52, 92};
    msg(SetRect, 0, (Q)r);
    report();
    note(msg(FmtLines, 0, 0));
    report();
    notifications();
    done();
}
