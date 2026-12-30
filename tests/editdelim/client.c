// Compare breaks before and at the first overflow, relative to a stable
// row of digits. Measure the materialized and unformatted boundaries too.
#include "../multiline/field.h"
static W buf[128];
static D edge;
static void inspect(const W *s, D back) {
    for (D i = 0; i < 96; ++i)
        buf[i] = '0';
    D split = edge - back;
    for (D i = 0; s[i]; ++i)
        buf[split + i] = s[i];
    CHECK(msg(SetText, 0, (Q)buf), 8);
    note(msg(LineIndex, 1, 0) - split);
    note(msg(LineLength, 0, 0) - split);
    note(msg(LineIndex, 2, 0) - msg(LineIndex, 1, 0) - edge);
    msg(FmtLines, 1, 0);
    note(msg(LineIndex, 1, 0) - split);
    note(msg(LineLength, 0, 0) - split);
    msg(FmtLines, 0, 0);
    note(msg(LineIndex, 1, 0) - split);
}
void start(void) {
    open_field(0x1040, 120, 130);
    for (D i = 0; i < 96; ++i)
        buf[i] = '0';
    CHECK(msg(SetText, 0, (Q)buf), 7);
    edge = msg(LineIndex, 1, 0);
    CHECK(edge > 6 && edge < 30, 9);
    inspect(L"\r", 4);
    inspect(L"\n", 4);
    inspect(L"\t", 4);
    inspect(L" ", 4);
    inspect(L"   ", 1);
    inspect(L" \t", 1);
    inspect(L"\t ", 0);
    inspect(L"-", 4);
    inspect(L"/", 4);
    inspect(L"_", 4);
    inspect(L".", 4);
    inspect(L",", 4);
    inspect(L":", 4);
    inspect(L"--", 1);
    inspect(L"\r\r", 0);
    notifications();
    done();
}
