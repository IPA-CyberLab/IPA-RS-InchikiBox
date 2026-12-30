// Probe LF and CR next to the terminator and within a hard line.
#include "../multiline/field.h"
static void inspect(const W *s) {
    CHECK(msg(SetText, 0, (Q)s), 7);
    note(msg(CountLines, 0, 0));
    note(msg(LineIndex, 1, 0));
    note(msg(LineLength, 0, 0));
    note(msg(LineLength, msg(Length, 0, 0), 0));
    W text[16] = {15};
    D n = msg(GetLine, 0, (Q)text);
    CHECK(n < COUNT(text), 8);
    note(n);
    note(checksum(text, n));
}
void start(void) {
    open_field(0xc0, 264, 129);
    inspect(L"\n");
    inspect(L"\nB");
    inspect(L"A\n");
    inspect(L"A\nB\n");
    inspect(L"\r");
    inspect(L"\r\r");
    inspect(L"\r\n");
    inspect(L"\r\n\n");
    inspect(L"A\n\r\nB");
    inspect(L"A\r\r\nB");
    inspect(L"A\r\r\r\nB");
    inspect(L"ab\r\ncd\r\n");
    for (D i = 0; i < 4; i++)
        for (D end = 4; end <= 8; end++) {
            msg(SetSel, i, end);
            note(msg(LineLength, ~0ull, 0));
        }
    done();
}
