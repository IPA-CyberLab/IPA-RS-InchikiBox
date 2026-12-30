// Recheck solitary control characters when horizontal scrolling is off.
// Include the actual characters returned at the first possible line break.
#include "../multiline/field.h"
static void inspect(const W *s) {
    CHECK(msg(SetText, 0, (Q)s), 7);
    W line[32] = {31};
    D n = msg(GetLine, 0, (Q)line);
    CHECK(n < COUNT(line), 8);
    note(msg(CountLines, 0, 0));
    note(msg(LineIndex, 1, 0));
    note(msg(LineLength, 0, 0));
    note(n);
    note(checksum(line, n));
    msg(FmtLines, 1, 0);
    note(msg(Length, 0, 0));
}
void start(void) {
    open_field(0x1040, 228, 126);
    inspect(L"\r");
    inspect(L"\r1");
    inspect(L"\r12");
    inspect(L"1\r234");
    inspect(L"1\r\r234");
    inspect(L"1\r2\r\n34");
    inspect(L"1\n");
    inspect(L"1\n2");
    inspect(L"1\n23\n45");
    inspect(L"\n\n123");
    inspect(L"1\r\n\n23");
    inspect(L"1\r\r\n23");
    inspect(L"1\t23");
    inspect(L"1-23");
    inspect(L"1\r2\n34");
    notifications();
    done();
}
