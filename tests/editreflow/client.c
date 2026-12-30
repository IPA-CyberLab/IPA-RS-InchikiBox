// Track the positions returned by WM_GETTEXT across formatting and layout
// changes. Comparisons are local to this run, independent of font metrics.
#include "../multiline/field.h"
static const W original[] = L"alpha beta 123 abcdefghijklmnop qrs\r\nNew line";
static D baseline, previous;
static void report(void) {
    W text[256];
    D n = msg(GetText, COUNT(text), (Q)text), soft = 0;
    CHECK(n < COUNT(text) && !text[n], 8);
    for (D i = 2; i < n; i++)
        if (text[i - 2] == 13 && text[i - 1] == 13 && text[i] == 10)
            soft++;
    D lines = msg(CountLines, 0, 0), hash = checksum(text, n);
    if (!baseline && soft)
        baseline = hash;
    note(!!soft);
    note(lines == soft + 2);
    note(msg(Length, 0, 0) == n);
    note(hash == baseline);
    note(hash == previous);
    note(hash == checksum(original, COUNT(original) - 1));
    previous = hash;
}
void start(void) {
    open_field(0x1040, 120, 126);
    CHECK(msg(SetText, 0, (Q)original), 9);
    report();
    msg(FmtLines, 1, 0);
    report();
    int narrow[] = {4, 2, 56, 110}, wide[] = {4, 2, 119, 110};
    msg(SetRect, 0, (Q)narrow);
    report();
    msg(FmtLines, 1, 0);
    report();
    msg(FmtLines, 0, 0);
    report();
    msg(FmtLines, 1, 0);
    report();
    msg(SetRectNP, 0, (Q)wide);
    report();
    CHECK(msg(SetText, 0, (Q)original), 10);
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
    msg(FmtLines, 0, 0);
    report();
    notifications();
    done();
}
