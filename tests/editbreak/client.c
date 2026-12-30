// Exercise line endings without word wrapping. Preserve each source
// string exactly, even where a break is only a display convention.
#include "../multiline/field.h"
static void read_text(const W *text) {
    CHECK(msg(SetText, 0, (Q)text), 7);
    snapshot();
    for (unsigned i = 0; i < 3; i++)
        note(msg(LineIndex, i, 0));
    note(msg(LineLength, 0, 0));
    note(msg(LineLength, ~0ull, 0));
}
void start(void) {
    open_field(0xc0, 314, 111);
    note(msg(Code, 0, 0));
    note(msg(Code, 13, 0));
    read_text(L"A\nB");
    read_text(L"A\rB");
    read_text(L"A\r\nB");
    read_text(L"A\r\r\nB");
    read_text(L"\r\n\r\n");
    read_text(L"\n\n");
    read_text(L"一行目\u2028二行目");
    read_text(L"\U0001f4dd\r\n東京");
    read_text(L"abc\r");
    notifications();
    done();
}
